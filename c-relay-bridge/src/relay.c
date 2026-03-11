#include "relay.h"
#include <cjson/cJSON.h>

/* ══════════════════════════════════════════════════════════════════════
   Utilities
   ══════════════════════════════════════════════════════════════════════ */

/* read exactly n bytes, return -1 on error/EOF */
static ssize_t read_full(int fd, void *buf, size_t n) {
    size_t done = 0;
    while (done < n) {
        ssize_t r = read(fd, (char *)buf + done, n - done);
        if (r <= 0) return -1;
        done += r;
    }
    return (ssize_t)done;
}

/* write exactly n bytes */
static ssize_t write_full(int fd, const void *buf, size_t n) {
    size_t done = 0;
    while (done < n) {
        ssize_t r = write(fd, (const char *)buf + done, n - done);
        if (r <= 0) return -1;
        done += r;
    }
    return (ssize_t)done;
}

/* topic pattern match: ">" = all, "prefix.>" = prefix match, else exact */
static int match_topic(const char *topic, const char *pattern) {
    if (strcmp(pattern, ">") == 0) return 1;
    size_t plen = strlen(pattern);
    if (plen >= 2 && strcmp(pattern + plen - 2, ".>") == 0) {
        return strncmp(topic, pattern, plen - 2) == 0;
    }
    return strcmp(topic, pattern) == 0;
}

/* set socket options for relay */
static void set_sock_opts(int fd) {
    int flag = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));
    int buf = 2 * 1024 * 1024;
    setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &buf, sizeof(buf));
}

/* ══════════════════════════════════════════════════════════════════════
   Client
   ══════════════════════════════════════════════════════════════════════ */

Client *client_new(int fd, const char *addr, Relay *r) {
    Client *c = calloc(1, sizeof(Client));
    if (!c) return NULL;
    c->fd    = fd;
    c->relay = r;
    snprintf(c->addr, ADDR_LEN, "%s", addr);
    pthread_mutex_init(&c->send_mu,  NULL);
    pthread_cond_init (&c->send_cv,  NULL);
    pthread_mutex_init(&c->close_mu, NULL);
    return c;
}

void client_close(Client *c) {
    pthread_mutex_lock(&c->close_mu);
    if (!c->closing) {
        c->closing = 1;
        shutdown(c->fd, SHUT_RDWR);
        close(c->fd);
        /* wake up send thread */
        pthread_mutex_lock(&c->send_mu);
        pthread_cond_signal(&c->send_cv);
        pthread_mutex_unlock(&c->send_mu);
    }
    pthread_mutex_unlock(&c->close_mu);
}

void client_free(Client *c) {
    /* drain send queue */
    SendItem *it = c->send_head;
    while (it) { SendItem *nx = it->next; free(it->data); free(it); it = nx; }
    /* free topic filters */
    for (int ch = 0; ch < 256; ch++) {
        for (int i = 0; i < c->filter_count[ch]; i++)
            free(c->topic_filters[ch][i]);
        if (c->filter_count[ch]) free(c->topic_filters[ch]);
    }
    pthread_mutex_destroy(&c->send_mu);
    pthread_cond_destroy (&c->send_cv);
    pthread_mutex_destroy(&c->close_mu);
    free(c);
}

int client_matches_topic(Client *c, uint8_t ch, const char *topic) {
    if (c->filter_count[ch] == 0) return 1;  /* no filter = accept all */
    for (int i = 0; i < c->filter_count[ch]; i++)
        if (match_topic(topic, c->topic_filters[ch][i])) return 1;
    return 0;
}

/* enqueue serialized frame bytes into client's send queue */
int client_enqueue(Client *c, const uint8_t *buf, size_t len) {
    pthread_mutex_lock(&c->send_mu);
    if (c->closing || c->send_count >= SEND_QUEUE_CAP) {
        pthread_mutex_unlock(&c->send_mu);
        return -1;
    }
    SendItem *it = malloc(sizeof(SendItem));
    if (!it) { pthread_mutex_unlock(&c->send_mu); return -1; }
    it->data = malloc(len);
    if (!it->data) { free(it); pthread_mutex_unlock(&c->send_mu); return -1; }
    memcpy(it->data, buf, len);
    it->len  = len;
    it->next = NULL;
    if (c->send_tail) c->send_tail->next = it;
    else              c->send_head = it;
    c->send_tail = it;
    c->send_count++;
    pthread_cond_signal(&c->send_cv);
    pthread_mutex_unlock(&c->send_mu);
    return 0;
}

/* ══════════════════════════════════════════════════════════════════════
   Relay
   ══════════════════════════════════════════════════════════════════════ */

Relay *relay_new(AppConfig *cfg) {
    Relay *r = calloc(1, sizeof(Relay));
    if (!r) return NULL;
    r->config     = cfg;
    r->start_time = time(NULL);
    pthread_rwlock_init(&r->clients_lock, NULL);
    pthread_rwlock_init(&r->subs_lock,    NULL);
    pthread_mutex_init (&r->stats_mu,     NULL);
    return r;
}

void relay_free(Relay *r) {
    for (int ch = 0; ch < 256; ch++) free(r->subscribers[ch].list);
    pthread_rwlock_destroy(&r->clients_lock);
    pthread_rwlock_destroy(&r->subs_lock);
    pthread_mutex_destroy (&r->stats_mu);
    free(r);
}

/* update client/bridge counts while holding write lock (or call from caller) */
static void relay_recount(Relay *r) {
    int cl = 0, br = 0;
    for (int i = 0; i < r->client_count; i++) {
        if (r->clients[i]->is_bridge) br++; else cl++;
    }
    pthread_mutex_lock(&r->stats_mu);
    r->clients_cnt = cl;
    r->bridges_cnt = br;
    pthread_mutex_unlock(&r->stats_mu);
}

void relay_add_client(Relay *r, Client *c) {
    pthread_rwlock_wrlock(&r->clients_lock);
    if (r->client_count < MAX_CLIENTS)
        r->clients[r->client_count++] = c;
    relay_recount(r);
    pthread_rwlock_unlock(&r->clients_lock);
}

void relay_remove_client(Relay *r, Client *c) {
    pthread_rwlock_wrlock(&r->clients_lock);
    for (int i = 0; i < r->client_count; i++) {
        if (r->clients[i] == c) {
            r->clients[i] = r->clients[--r->client_count];
            break;
        }
    }
    relay_recount(r);
    pthread_rwlock_unlock(&r->clients_lock);

    /* remove from all subscriber lists */
    pthread_rwlock_wrlock(&r->subs_lock);
    for (int ch = 0; ch < 256; ch++) {
        SubList *sl = &r->subscribers[ch];
        for (int i = 0; i < sl->count; i++) {
            if (sl->list[i] == c) {
                sl->list[i] = sl->list[--sl->count];
                break;
            }
        }
    }
    pthread_rwlock_unlock(&r->subs_lock);
}

void relay_subscribe(Relay *r, Client *c, uint8_t ch,
                     const char **topics, int ntopics) {
    pthread_rwlock_wrlock(&r->subs_lock);

    SubList *sl = &r->subscribers[ch];
    /* grow if needed */
    if (sl->count >= sl->cap) {
        int ncap = sl->cap ? sl->cap * 2 : 8;
        Client **nl = realloc(sl->list, ncap * sizeof(Client *));
        if (!nl) { pthread_rwlock_unlock(&r->subs_lock); return; }
        sl->list = nl; sl->cap = ncap;
    }
    /* avoid duplicate subscription */
    for (int i = 0; i < sl->count; i++)
        if (sl->list[i] == c) goto done;
    sl->list[sl->count++] = c;

done:
    client_subscribe_set(c, ch);

    /* store topic filters */
    if (ntopics > 0 && c->filter_count[ch] == 0) {
        c->topic_filters[ch] = malloc(ntopics * sizeof(char *));
        if (c->topic_filters[ch]) {
            for (int i = 0; i < ntopics; i++)
                c->topic_filters[ch][i] = strdup(topics[i]);
            c->filter_count[ch] = ntopics;
        }
    }

    pthread_rwlock_unlock(&r->subs_lock);

    /* log */
    const char *pfx = c->is_bridge ? "Bridge" : "Client";
    char tinfo[256] = "all";
    if (ntopics > 0) {
        tinfo[0] = '\0';
        for (int i = 0; i < ntopics; i++) {
            if (i) strncat(tinfo, ",", sizeof(tinfo)-1);
            strncat(tinfo, topics[i], sizeof(tinfo)-1);
        }
    }
    LOG("📡 [Subscribe] %s %s -> ch 0x%02X (topics: %s)",
        pfx, c->addr, ch, tinfo);
}

void relay_broadcast(Relay *r, uint8_t ch, const char *topic,
                     const uint8_t *data, size_t data_len, Client *sender) {
    /* build serialised frame: [ch][4B len][1B topicLen][topic][data] */
    size_t tlen   = topic ? strlen(topic) : 0;
    if (tlen > MAX_TOPIC_LEN) tlen = MAX_TOPIC_LEN;
    size_t total  = 1 + tlen + data_len;  /* 1B topicLen + topic + data */
    size_t flen   = 5 + total;            /* header + payload */
    uint8_t *frame = malloc(flen);
    if (!frame) return;

    frame[0] = ch;
    be32_write(frame + 1, (uint32_t)total);
    frame[5] = (uint8_t)tlen;
    if (tlen) memcpy(frame + 6, topic, tlen);
    if (data_len) memcpy(frame + 6 + tlen, data, data_len);

    /* snapshot subscriber list */
    pthread_rwlock_rdlock(&r->subs_lock);
    SubList *sl = &r->subscribers[ch];
    int cnt = sl->count;
    Client **snap = cnt > 0 ? malloc(cnt * sizeof(Client *)) : NULL;
    if (snap) memcpy(snap, sl->list, cnt * sizeof(Client *));
    pthread_rwlock_unlock(&r->subs_lock);

    for (int i = 0; i < cnt; i++) {
        Client *c = snap[i];
        if (c == sender) continue;
        if (!client_matches_topic(c, ch, topic)) continue;

        if (client_enqueue(c, frame, flen) == 0) {
            pthread_mutex_lock(&r->stats_mu);
            r->tx_frames[ch]++;
            pthread_mutex_unlock(&r->stats_mu);
        } else {
            pthread_mutex_lock(&r->stats_mu);
            r->dropped[ch]++;
            pthread_mutex_unlock(&r->stats_mu);
        }
    }

    free(snap);
    free(frame);
}

/* ══════════════════════════════════════════════════════════════════════
   Auth
   ══════════════════════════════════════════════════════════════════════ */

static int do_auth(Client *c, const char *expected_token) {
    /* set read timeout */
    struct timeval tv = { AUTH_TIMEOUT_SEC, 0 };
    setsockopt(c->fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    uint8_t hdr[5];
    if (read_full(c->fd, hdr, 5) != 5) return 0;

    if (hdr[0] != CHANNEL_AUTH) {
        LOG("⚠️  [Auth] 期望 0xFF 收到 0x%02X from %s", hdr[0], c->addr);
        return 0;
    }
    uint32_t dlen = be32_read(hdr + 1);
    if (dlen == 0 || dlen > 1024) return 0;

    char *token = malloc(dlen + 1);
    if (!token) return 0;
    if (read_full(c->fd, token, dlen) != (ssize_t)dlen) { free(token); return 0; }
    token[dlen] = '\0';

    int ok = strcmp(token, expected_token) == 0;
    if (!ok) LOG("⚠️  [Auth] Token 错误 from %s", c->addr);
    free(token);

    /* clear timeout */
    tv.tv_sec = 0;
    setsockopt(c->fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    return ok;
}

/* ══════════════════════════════════════════════════════════════════════
   Send thread
   ══════════════════════════════════════════════════════════════════════ */

static void *send_thread(void *arg) {
    Client *c = arg;
    pthread_detach(pthread_self());

    for (;;) {
        pthread_mutex_lock(&c->send_mu);
        while (!c->send_head && !c->closing)
            pthread_cond_wait(&c->send_cv, &c->send_mu);

        if (c->closing && !c->send_head) {
            pthread_mutex_unlock(&c->send_mu);
            break;
        }

        /* drain the whole queue */
        SendItem *head = c->send_head;
        c->send_head = c->send_tail = NULL;
        c->send_count = 0;
        pthread_mutex_unlock(&c->send_mu);

        while (head) {
            SendItem *nx = head->next;
            if (!c->closing)
                write_full(c->fd, head->data, head->len);
            free(head->data);
            free(head);
            head = nx;
        }
    }
    return NULL;
}

/* ══════════════════════════════════════════════════════════════════════
   Receive loop  (runs in recv_thread or bridge_thread)
   ══════════════════════════════════════════════════════════════════════ */

static void recv_loop(Client *c) {
    Relay *r = c->relay;

    for (;;) {
        uint8_t hdr[5];
        if (read_full(c->fd, hdr, 5) != 5) break;

        uint8_t  ch   = hdr[0];
        uint32_t dlen = be32_read(hdr + 1);

        if (dlen > (uint32_t)MAX_FRAME_SIZE) {
            LOG("⚠️  [Drop] 超大帧 %u bytes from %s", dlen, c->addr);
            break;
        }

        /* dlen == 0: subscribe request */
        if (dlen == 0) {
            relay_subscribe(r, c, ch, NULL, 0);
            continue;
        }

        uint8_t *payload = malloc(dlen);
        if (!payload) break;
        if (read_full(c->fd, payload, dlen) != (ssize_t)dlen) { free(payload); break; }

        /* parse topic */
        uint8_t tlen = payload[0];
        if (tlen > dlen - 1) { free(payload); break; }

        char topic[MAX_TOPIC_LEN + 1] = "";
        if (tlen > 0) {
            memcpy(topic, payload + 1, tlen);
            topic[tlen] = '\0';
        }
        uint8_t *data     = payload + 1 + tlen;
        size_t   data_len = dlen - 1 - tlen;

        pthread_mutex_lock(&r->stats_mu);
        r->rx_frames[ch]++;
        pthread_mutex_unlock(&r->stats_mu);

        relay_broadcast(r, ch, topic, data, data_len, c);
        free(payload);
    }
}

/* ══════════════════════════════════════════════════════════════════════
   Client handler (thread per accepted connection)
   ══════════════════════════════════════════════════════════════════════ */

typedef struct { Relay *relay; int fd; char addr[ADDR_LEN]; char token[TOKEN_LEN]; } HandlerArg;

static void *client_handler(void *arg) {
    HandlerArg *ha = arg;
    pthread_detach(pthread_self());

    Client *c = client_new(ha->fd, ha->addr, ha->relay);
    free(ha);
    if (!c) return NULL;

    if (!do_auth(c, c->relay->config->local_servers[0].auth_token)) {
        /* find the matching server by fd (passed via socket options) */
        /* NOTE: auth token is passed in the HandlerArg but was simplified here.
           The full implementation passes it properly - see listener thread below. */
        LOG("❌ [Auth Failed] %s", c->addr);
        client_close(c); client_free(c);
        return NULL;
    }

    c->authenticated = 1;
    LOG("✅ [Connect] %s", c->addr);
    relay_add_client(c->relay, c);

    pthread_create(&c->send_tid, NULL, send_thread, c);
    recv_loop(c);

    relay_remove_client(c->relay, c);
    client_close(c);
    LOG("❌ [Disconnect] %s", c->addr);
    client_free(c);
    return NULL;
}

/* ══════════════════════════════════════════════════════════════════════
   Local server listener
   ══════════════════════════════════════════════════════════════════════ */

/* extended handler arg that includes the auth token */
typedef struct {
    Relay *relay;
    int    fd;
    char   addr[ADDR_LEN];
    char   token[TOKEN_LEN];
} ClientArg;

static void *client_thread(void *arg) {
    ClientArg *ca = arg;
    pthread_detach(pthread_self());

    Client *c = client_new(ca->fd, ca->addr, ca->relay);
    char token[TOKEN_LEN];
    snprintf(token, TOKEN_LEN, "%s", ca->token);
    free(ca);
    if (!c) return NULL;

    if (!do_auth(c, token)) {
        LOG("❌ [Auth Failed] %s", c->addr);
        client_close(c); client_free(c);
        return NULL;
    }

    c->authenticated = 1;
    LOG("✅ [Connect] %s", c->addr);
    relay_add_client(c->relay, c);

    pthread_create(&c->send_tid, NULL, send_thread, c);
    recv_loop(c);

    relay_remove_client(c->relay, c);
    client_close(c);
    LOG("❌ [Disconnect] %s", c->addr);
    client_free(c);
    return NULL;
}

static void *listener_thread(void *arg) {
    ListenerArg *la = arg;
    pthread_detach(pthread_self());

    int sfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sfd < 0) { LOG("❌ [Socket] %s", strerror(errno)); return NULL; }

    int opt = 1;
    setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in sa = {0};
    sa.sin_family      = AF_INET;
    sa.sin_addr.s_addr = INADDR_ANY;
    sa.sin_port        = htons((uint16_t)la->server->port);

    if (bind(sfd, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        LOG("❌ [Bind %d] %s", la->server->port, strerror(errno));
        close(sfd); return NULL;
    }
    listen(sfd, 128);

    const char *js = la->server->enable_js ? "ON" : "OFF";
    LOG("✅ [Server] %s port:%d JS:%s", la->server->name, la->server->port, js);

    for (;;) {
        struct sockaddr_in ca_addr = {0};
        socklen_t ca_len = sizeof(ca_addr);
        int cfd = accept(sfd, (struct sockaddr *)&ca_addr, &ca_len);
        if (cfd < 0) { if (errno != EINTR) LOG("⚠️  [Accept] %s", strerror(errno)); continue; }

        set_sock_opts(cfd);

        ClientArg *ca = malloc(sizeof(ClientArg));
        if (!ca) { close(cfd); continue; }
        ca->relay = la->relay;
        ca->fd    = cfd;
        snprintf(ca->addr,  ADDR_LEN,  "%s:%d",
                 inet_ntoa(ca_addr.sin_addr), ntohs(ca_addr.sin_port));
        snprintf(ca->token, TOKEN_LEN, "%s", la->server->auth_token);

        pthread_t tid;
        pthread_create(&tid, NULL, client_thread, ca);
    }
    return NULL;
}

/* ══════════════════════════════════════════════════════════════════════
   Bridge  (reconnecting client to remote relay)
   ══════════════════════════════════════════════════════════════════════ */

/* Map config topics → channel subscribers using channel_mappings */
typedef struct { uint8_t ch; char topics[MAX_TOPICS][TOPIC_LEN]; int n; } ChanTopics;

static void build_channel_topic_map(const Relay *r, const RemoteTask *task,
                                    ChanTopics *out, int *out_count) {
    *out_count = 0;
    AppConfig *cfg = r->config;

    if (task->topic_count == 0) {
        /* subscribe all channels */
        if (cfg->mapping_count > 0) {
            for (int i = 0; i < cfg->mapping_count && *out_count < 32; i++) {
                out[*out_count].ch = cfg->channel_mappings[i].id;
                snprintf(out[*out_count].topics[0], TOPIC_LEN, ">");
                out[*out_count].n = 1;
                (*out_count)++;
            }
        } else {
            uint8_t defaults[] = {CHANNEL_VIDEO, CHANNEL_AUDIO, CHANNEL_CMD, CHANNEL_RESULT};
            for (int i = 0; i < 4; i++) {
                out[i].ch = defaults[i];
                snprintf(out[i].topics[0], TOPIC_LEN, ">");
                out[i].n = 1;
            }
            *out_count = 4;
        }
        return;
    }

    for (int ti = 0; ti < task->topic_count; ti++) {
        const char *topic = task->topics[ti];
        int matched = 0;

        for (int mi = 0; mi < cfg->mapping_count && !matched; mi++) {
            const ChannelMapping *cm = &cfg->channel_mappings[mi];
            for (int pi = 0; pi < cm->prefix_count && !matched; pi++) {
                if (strncmp(topic, cm->topic_prefix[pi], strlen(cm->topic_prefix[pi])) == 0) {
                    /* find or create slot for this channel */
                    int slot = -1;
                    for (int si = 0; si < *out_count; si++)
                        if (out[si].ch == cm->id) { slot = si; break; }
                    if (slot < 0 && *out_count < 32) { slot = (*out_count)++; out[slot].ch = cm->id; out[slot].n = 0; }
                    if (slot >= 0 && out[slot].n < MAX_TOPICS)
                        snprintf(out[slot].topics[out[slot].n++], TOPIC_LEN, "%s", topic);
                    matched = 1;
                }
            }
        }

        if (!matched) {
            LOG("⚠️  [Bridge] topic '%s' 未匹配，使用 0x01", topic);
            int slot = -1;
            for (int si = 0; si < *out_count; si++)
                if (out[si].ch == CHANNEL_VIDEO) { slot = si; break; }
            if (slot < 0 && *out_count < 32) { slot = (*out_count)++; out[slot].ch = CHANNEL_VIDEO; out[slot].n = 0; }
            if (slot >= 0 && out[slot].n < MAX_TOPICS)
                snprintf(out[slot].topics[out[slot].n++], TOPIC_LEN, "%s", topic);
        }
    }
}

static uint8_t *build_auth_frame(const char *token, size_t *out_len) {
    size_t tlen = strlen(token);
    uint8_t *frame = malloc(5 + tlen);
    if (!frame) return NULL;
    frame[0] = CHANNEL_AUTH;
    be32_write(frame + 1, (uint32_t)tlen);
    memcpy(frame + 5, token, tlen);
    *out_len = 5 + tlen;
    return frame;
}

static uint8_t build_subscribe_frame[5];
static uint8_t *make_subscribe_frame(uint8_t ch) {
    build_subscribe_frame[0] = ch;
    be32_write(build_subscribe_frame + 1, 0);
    return build_subscribe_frame;
}

static void *bridge_thread(void *arg) {
    BridgeArg *ba = arg;
    pthread_detach(pthread_self());

    Relay      *r    = ba->relay;
    RemoteTask *task = ba->task;
    char        logpfx[128];
    snprintf(logpfx, sizeof(logpfx), "[%s-%s]", ba->mode, task->url);

    for (;;) {
        if (r->stopping) break;
        LOG("%s 连接中...", logpfx);

        /* parse tcp://host:port */
        char host[128] = ""; int port = 0;
        const char *url = task->url;
        if (strncmp(url, "tcp://", 6) == 0) url += 6;
        sscanf(url, "%127[^:]:%d", host, &port);
        if (!host[0] || !port) { sleep(RECONNECT_SEC); continue; }

        /* resolve & connect */
        struct addrinfo hints = {0}, *res;
        hints.ai_family   = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        char portstr[16]; snprintf(portstr, sizeof(portstr), "%d", port);
        if (getaddrinfo(host, portstr, &hints, &res) != 0) { sleep(RECONNECT_SEC); continue; }

        int fd = socket(AF_INET, SOCK_STREAM, 0);
        struct timeval tv = {10, 0};
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        if (connect(fd, res->ai_addr, res->ai_addrlen) < 0) {
            freeaddrinfo(res); close(fd);
            LOG("❌ %s 连接失败: %s，%ds 后重试", logpfx, strerror(errno), RECONNECT_SEC);
            sleep(RECONNECT_SEC); continue;
        }
        freeaddrinfo(res);
        /* clear connect timeout */
        tv.tv_sec = 0;
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        set_sock_opts(fd);

        LOG("✅ %s 连接成功", logpfx);

        /* send auth */
        size_t alen; uint8_t *af = build_auth_frame(task->auth_token, &alen);
        if (!af || write_full(fd, af, alen) != (ssize_t)alen) {
            free(af); close(fd);
            LOG("❌ %s 认证发送失败", logpfx);
            sleep(RECONNECT_SEC); continue;
        }
        free(af);

        Client *c = client_new(fd, task->url, r);
        if (!c) { close(fd); sleep(RECONNECT_SEC); continue; }
        c->authenticated = 1;
        c->is_bridge     = 1;
        snprintf(c->bridge_name, NAME_LEN, "%s", task->name);
        relay_add_client(r, c);

        /* subscribe channels */
        ChanTopics ctmap[32]; int ctcount = 0;
        build_channel_topic_map(r, task, ctmap, &ctcount);
        for (int i = 0; i < ctcount; i++) {
            write_full(fd, make_subscribe_frame(ctmap[i].ch), 5);
            const char *tptrs[MAX_TOPICS];
            for (int j = 0; j < ctmap[i].n; j++) tptrs[j] = ctmap[i].topics[j];
            relay_subscribe(r, c, ctmap[i].ch, tptrs, ctmap[i].n);
        }

        LOG("🔗 %s 就绪 | Mode: %s", logpfx, ba->mode);

        pthread_create(&c->send_tid, NULL, send_thread, c);
        recv_loop(c);

        relay_remove_client(r, c);
        client_close(c);
        LOG("⚠️  %s 断开，%ds 后重连...", logpfx, RECONNECT_SEC);
        client_free(c);
        sleep(RECONNECT_SEC);
    }

    free(ba);
    return NULL;
}

/* ══════════════════════════════════════════════════════════════════════
   Status writer
   ══════════════════════════════════════════════════════════════════════ */

void relay_write_status(Relay *r, const char *path) {
    cJSON *root = cJSON_CreateObject();

    pthread_mutex_lock(&r->stats_mu);
    int cl = r->clients_cnt, br = r->bridges_cnt;
    int64_t uptime = (int64_t)(time(NULL) - r->start_time);
    pthread_mutex_unlock(&r->stats_mu);

    cJSON_AddNumberToObject(root, "clients",        cl);
    cJSON_AddNumberToObject(root, "bridges",        br);
    cJSON_AddNumberToObject(root, "uptime_seconds", (double)uptime);

    /* channel stats */
    cJSON *chans = cJSON_CreateArray();
    pthread_mutex_lock(&r->stats_mu);
    AppConfig *cfg = r->config;
    if (cfg->mapping_count > 0) {
        for (int i = 0; i < cfg->mapping_count; i++) {
            uint8_t id = cfg->channel_mappings[i].id;
            cJSON *ch = cJSON_CreateObject();
            cJSON_AddStringToObject(ch, "name", cfg->channel_mappings[i].name);
            char idstr[8]; snprintf(idstr, sizeof(idstr), "0x%02X", id);
            cJSON_AddStringToObject(ch, "id",      idstr);
            cJSON_AddNumberToObject(ch, "rx",      (double)r->rx_frames[id]);
            cJSON_AddNumberToObject(ch, "tx",      (double)r->tx_frames[id]);
            cJSON_AddNumberToObject(ch, "dropped", (double)r->dropped[id]);
            cJSON_AddItemToArray(chans, ch);
        }
    } else {
        struct { uint8_t id; const char *name; } defs[] = {
            {0x01,"视频流"},{0x02,"音频流"},{0x03,"命令"},{0x04,"结果"}
        };
        for (int i = 0; i < 4; i++) {
            cJSON *ch = cJSON_CreateObject();
            cJSON_AddStringToObject(ch, "name", defs[i].name);
            char idstr[8]; snprintf(idstr,sizeof(idstr),"0x%02X",defs[i].id);
            cJSON_AddStringToObject(ch, "id",      idstr);
            cJSON_AddNumberToObject(ch, "rx",      (double)r->rx_frames[defs[i].id]);
            cJSON_AddNumberToObject(ch, "tx",      (double)r->tx_frames[defs[i].id]);
            cJSON_AddNumberToObject(ch, "dropped", (double)r->dropped[defs[i].id]);
            cJSON_AddItemToArray(chans, ch);
        }
    }
    pthread_mutex_unlock(&r->stats_mu);
    cJSON_AddItemToObject(root, "channels", chans);

    /* client list */
    cJSON *clist = cJSON_CreateArray();
    pthread_rwlock_rdlock(&r->clients_lock);
    for (int i = 0; i < r->client_count; i++) {
        Client *c = r->clients[i];
        cJSON *co = cJSON_CreateObject();
        cJSON_AddStringToObject(co, "addr",      c->addr);
        cJSON_AddBoolToObject  (co, "is_bridge", c->is_bridge);
        if (c->bridge_name[0])
            cJSON_AddStringToObject(co, "name", c->bridge_name);
        cJSON *chs = cJSON_CreateArray();
        for (int ch = 0; ch < 256; ch++)
            if (client_is_subscribed(c, (uint8_t)ch)) {
                char buf[8]; snprintf(buf, sizeof(buf), "0x%02X", ch);
                cJSON_AddItemToArray(chs, cJSON_CreateString(buf));
            }
        cJSON_AddItemToObject(co, "channels", chs);
        cJSON_AddItemToArray(clist, co);
    }
    pthread_rwlock_unlock(&r->clients_lock);
    cJSON_AddItemToObject(root, "client_list", clist);

    char *str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!str) return;

    FILE *f = fopen(path, "w");
    if (f) { fputs(str, f); fclose(f); }
    free(str);
}

typedef struct { Relay *relay; const char *path; } StatusArg;

static void *status_writer_thread(void *arg) {
    StatusArg *sa = arg;
    pthread_detach(pthread_self());
    while (!sa->relay->stopping) {
        relay_write_status(sa->relay, sa->path);
        sleep(STATUS_INTERVAL);
    }
    free(sa);
    return NULL;
}

/* ══════════════════════════════════════════════════════════════════════
   Run  (main entry point, blocks forever)
   ══════════════════════════════════════════════════════════════════════ */

void relay_run(Relay *r, const char *status_path) {
    AppConfig *cfg = r->config;

    /* local servers */
    for (int i = 0; i < cfg->server_count; i++) {
        ListenerArg *la = malloc(sizeof(ListenerArg));
        la->relay  = r;
        la->server = &cfg->local_servers[i];
        pthread_t tid; pthread_create(&tid, NULL, listener_thread, la);
    }

    /* pull bridges */
    for (int i = 0; i < cfg->pull_count; i++) {
        BridgeArg *ba = malloc(sizeof(BridgeArg));
        ba->relay = r; ba->task = &cfg->remote_pulls[i]; ba->mode = "Pull";
        pthread_t tid; pthread_create(&tid, NULL, bridge_thread, ba);
    }

    /* push bridges */
    for (int i = 0; i < cfg->push_count; i++) {
        BridgeArg *ba = malloc(sizeof(BridgeArg));
        ba->relay = r; ba->task = &cfg->remote_pushs[i]; ba->mode = "Push";
        pthread_t tid; pthread_create(&tid, NULL, bridge_thread, ba);
    }

    /* status writer */
    if (status_path) {
        StatusArg *sa = malloc(sizeof(StatusArg));
        sa->relay = r; sa->path = status_path;
        pthread_t tid; pthread_create(&tid, NULL, status_writer_thread, sa);
    }

    /* stats reporter every 30s */
    while (!r->stopping) {
        sleep(30);
        pthread_mutex_lock(&r->stats_mu);
        printf("\n📊 [Stats] Clients:%d Bridges:%d Uptime:%llds\n",
               r->clients_cnt, r->bridges_cnt,
               (long long)(time(NULL) - r->start_time));
        printf("   RX: V=%llu A=%llu C=%llu R=%llu\n",
               (unsigned long long)r->rx_frames[0x01],
               (unsigned long long)r->rx_frames[0x02],
               (unsigned long long)r->rx_frames[0x03],
               (unsigned long long)r->rx_frames[0x04]);
        printf("   TX: V=%llu A=%llu C=%llu R=%llu\n",
               (unsigned long long)r->tx_frames[0x01],
               (unsigned long long)r->tx_frames[0x02],
               (unsigned long long)r->tx_frames[0x03],
               (unsigned long long)r->tx_frames[0x04]);
        pthread_mutex_unlock(&r->stats_mu);
        fflush(stdout);
    }
}
