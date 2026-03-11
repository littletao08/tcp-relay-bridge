#include "relay.h"
#include <cjson/cJSON.h>

/* ── Utilities ──────────────────────────────────────────────────────── */

int file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

int ensure_dir(const char *path) {
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s", path);
    /* strip filename */
    char *slash = strrchr(tmp, '/');
    if (!slash) return 0;
    *slash = '\0';
    /* mkdir -p equivalent (single level, config dir is always /etc/xxx) */
    struct stat st;
    if (stat(tmp, &st) == 0) return 0;
    return mkdir(tmp, 0755);
}

/* ── JSON helpers ───────────────────────────────────────────────────── */

static const char *jstr(cJSON *obj, const char *key, const char *def) {
    cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    return (v && cJSON_IsString(v)) ? v->valuestring : def;
}

static int64_t jint(cJSON *obj, const char *key, int64_t def) {
    cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    return (v && cJSON_IsNumber(v)) ? (int64_t)v->valuedouble : def;
}

static int jbool(cJSON *obj, const char *key, int def) {
    cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!v) return def;
    if (cJSON_IsTrue(v))  return 1;
    if (cJSON_IsFalse(v)) return 0;
    if (cJSON_IsNumber(v)) return v->valueint != 0;
    return def;
}

/* ── Load ───────────────────────────────────────────────────────────── */

AppConfig *config_load(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { LOG("❌ [Config] 无法打开: %s", path); return NULL; }

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    rewind(f);
    if (sz <= 0 || sz > 4*1024*1024) { fclose(f); return NULL; }

    char *buf = malloc(sz + 1);
    if (!buf) { fclose(f); return NULL; }
    fread(buf, 1, sz, f);
    buf[sz] = '\0';
    fclose(f);

    cJSON *root = cJSON_Parse(buf);
    free(buf);
    if (!root) {
        LOG("❌ [Config] JSON 解析失败: %s", cJSON_GetErrorPtr());
        return NULL;
    }

    AppConfig *cfg = calloc(1, sizeof(AppConfig));
    if (!cfg) { cJSON_Delete(root); return NULL; }

    /* local_servers */
    cJSON *srvs = cJSON_GetObjectItemCaseSensitive(root, "local_servers");
    cJSON *srv;
    cJSON_ArrayForEach(srv, srvs) {
        if (cfg->server_count >= MAX_SERVERS) break;
        LocalServer *s = &cfg->local_servers[cfg->server_count++];
        snprintf(s->name,       NAME_LEN,  "%s", jstr(srv,"name",""));
        snprintf(s->auth_token, TOKEN_LEN, "%s", jstr(srv,"auth_token",""));
        s->port       = (int)jint(srv, "port", 0);
        s->enable_js  = jbool(srv, "enable_js", 0);
        s->js_max_mem = jint(srv, "js_max_mem", 0);

        cJSON *streams = cJSON_GetObjectItemCaseSensitive(srv, "streams");
        cJSON *st;
        cJSON_ArrayForEach(st, streams) {
            if (s->stream_count >= MAX_STREAMS) break;
            StreamConfig *sc = &s->streams[s->stream_count++];
            snprintf(sc->name, NAME_LEN, "%s", jstr(st,"name",""));
            sc->max_bytes = jint(st, "max_bytes", 0);
            cJSON *subjs = cJSON_GetObjectItemCaseSensitive(st, "subjects");
            cJSON *subj;
            cJSON_ArrayForEach(subj, subjs) {
                if (sc->subject_count >= MAX_SUBJECTS) break;
                if (cJSON_IsString(subj))
                    snprintf(sc->subjects[sc->subject_count++], SUBJECT_LEN, "%s", subj->valuestring);
            }
        }
    }

    /* remote_pulls */
    cJSON *pulls = cJSON_GetObjectItemCaseSensitive(root, "remote_pulls");
    cJSON *t;
    cJSON_ArrayForEach(t, pulls) {
        if (cfg->pull_count >= MAX_TASKS) break;
        RemoteTask *rt = &cfg->remote_pulls[cfg->pull_count++];
        snprintf(rt->name,       NAME_LEN,  "%s", jstr(t,"name",""));
        snprintf(rt->url,        URL_LEN,   "%s", jstr(t,"url",""));
        snprintf(rt->auth_token, TOKEN_LEN, "%s", jstr(t,"auth_token",""));
        rt->bind_local_port = (int)jint(t, "bind_local_port", 0);
        rt->use_remote_js   = jbool(t, "use_remote_js", 0);
        cJSON *topics = cJSON_GetObjectItemCaseSensitive(t, "topics");
        cJSON *tp;
        cJSON_ArrayForEach(tp, topics) {
            if (rt->topic_count >= MAX_TOPICS) break;
            if (cJSON_IsString(tp))
                snprintf(rt->topics[rt->topic_count++], TOPIC_LEN, "%s", tp->valuestring);
        }
    }

    /* remote_pushs */
    cJSON *pushs = cJSON_GetObjectItemCaseSensitive(root, "remote_pushs");
    cJSON_ArrayForEach(t, pushs) {
        if (cfg->push_count >= MAX_TASKS) break;
        RemoteTask *rt = &cfg->remote_pushs[cfg->push_count++];
        snprintf(rt->name,       NAME_LEN,  "%s", jstr(t,"name",""));
        snprintf(rt->url,        URL_LEN,   "%s", jstr(t,"url",""));
        snprintf(rt->auth_token, TOKEN_LEN, "%s", jstr(t,"auth_token",""));
        rt->bind_local_port = (int)jint(t, "bind_local_port", 0);
        rt->use_remote_js   = jbool(t, "use_remote_js", 0);
        cJSON *topics = cJSON_GetObjectItemCaseSensitive(t, "topics");
        cJSON *tp;
        cJSON_ArrayForEach(tp, topics) {
            if (rt->topic_count >= MAX_TOPICS) break;
            if (cJSON_IsString(tp))
                snprintf(rt->topics[rt->topic_count++], TOPIC_LEN, "%s", tp->valuestring);
        }
    }

    /* channel_mappings */
    cJSON *mappings = cJSON_GetObjectItemCaseSensitive(root, "channel_mappings");
    cJSON *m;
    cJSON_ArrayForEach(m, mappings) {
        if (cfg->mapping_count >= MAX_MAPPINGS) break;
        ChannelMapping *cm = &cfg->channel_mappings[cfg->mapping_count++];
        cm->id = (uint8_t)jint(m, "id", 0);
        snprintf(cm->name, NAME_LEN, "%s", jstr(m,"name",""));
        cJSON *pfxs = cJSON_GetObjectItemCaseSensitive(m, "topic_prefix");
        cJSON *pfx;
        cJSON_ArrayForEach(pfx, pfxs) {
            if (cm->prefix_count >= MAX_PREFIXES) break;
            if (cJSON_IsString(pfx))
                snprintf(cm->topic_prefix[cm->prefix_count++], PREFIX_LEN, "%s", pfx->valuestring);
        }
    }

    cJSON_Delete(root);
    return cfg;
}

/* ── Save ───────────────────────────────────────────────────────────── */

int config_save(const char *path, const AppConfig *cfg) {
    cJSON *root = cJSON_CreateObject();

    /* local_servers */
    cJSON *srvs = cJSON_CreateArray();
    for (int i = 0; i < cfg->server_count; i++) {
        const LocalServer *s = &cfg->local_servers[i];
        cJSON *obj = cJSON_CreateObject();
        cJSON_AddStringToObject(obj, "name",       s->name);
        cJSON_AddNumberToObject(obj, "port",        s->port);
        cJSON_AddBoolToObject  (obj, "enable_js",   s->enable_js);
        cJSON_AddNumberToObject(obj, "js_max_mem",  (double)s->js_max_mem);
        cJSON_AddStringToObject(obj, "auth_token",  s->auth_token);
        cJSON *sts = cJSON_CreateArray();
        for (int j = 0; j < s->stream_count; j++) {
            const StreamConfig *sc = &s->streams[j];
            cJSON *so = cJSON_CreateObject();
            cJSON_AddStringToObject(so, "name", sc->name);
            cJSON *subjs = cJSON_CreateArray();
            for (int k = 0; k < sc->subject_count; k++)
                cJSON_AddItemToArray(subjs, cJSON_CreateString(sc->subjects[k]));
            cJSON_AddItemToObject(so, "subjects", subjs);
            cJSON_AddNumberToObject(so, "max_bytes", (double)sc->max_bytes);
            cJSON_AddItemToArray(sts, so);
        }
        cJSON_AddItemToObject(obj, "streams", sts);
        cJSON_AddItemToArray(srvs, obj);
    }
    cJSON_AddItemToObject(root, "local_servers", srvs);

    /* helper macro for RemoteTask arrays */
#define ADD_TASKS(arr_name, tasks, count) do { \
    cJSON *arr = cJSON_CreateArray(); \
    for (int i = 0; i < (count); i++) { \
        const RemoteTask *rt = &(tasks)[i]; \
        cJSON *obj = cJSON_CreateObject(); \
        cJSON_AddStringToObject(obj, "name",            rt->name); \
        cJSON_AddStringToObject(obj, "url",             rt->url); \
        cJSON_AddStringToObject(obj, "auth_token",      rt->auth_token); \
        cJSON_AddNumberToObject(obj, "bind_local_port", rt->bind_local_port); \
        cJSON_AddBoolToObject  (obj, "use_remote_js",   rt->use_remote_js); \
        cJSON *tpa = cJSON_CreateArray(); \
        for (int j = 0; j < rt->topic_count; j++) \
            cJSON_AddItemToArray(tpa, cJSON_CreateString(rt->topics[j])); \
        cJSON_AddItemToObject(obj, "topics", tpa); \
        cJSON_AddItemToArray(arr, obj); \
    } \
    cJSON_AddItemToObject(root, (arr_name), arr); \
} while(0)

    ADD_TASKS("remote_pulls", cfg->remote_pulls, cfg->pull_count);
    ADD_TASKS("remote_pushs", cfg->remote_pushs, cfg->push_count);
#undef ADD_TASKS

    /* global_topics (empty array for compat) */
    cJSON_AddItemToObject(root, "global_topics", cJSON_CreateArray());

    /* channel_mappings */
    cJSON *maps = cJSON_CreateArray();
    for (int i = 0; i < cfg->mapping_count; i++) {
        const ChannelMapping *cm = &cfg->channel_mappings[i];
        cJSON *obj = cJSON_CreateObject();
        cJSON_AddNumberToObject(obj, "id",   cm->id);
        cJSON_AddStringToObject(obj, "name", cm->name);
        cJSON *pfxs = cJSON_CreateArray();
        for (int j = 0; j < cm->prefix_count; j++)
            cJSON_AddItemToArray(pfxs, cJSON_CreateString(cm->topic_prefix[j]));
        cJSON_AddItemToObject(obj, "topic_prefix", pfxs);
        cJSON_AddItemToArray(maps, obj);
    }
    cJSON_AddItemToObject(root, "channel_mappings", maps);

    char *str = cJSON_Print(root);
    cJSON_Delete(root);
    if (!str) return -1;

    ensure_dir(path);
    FILE *f = fopen(path, "w");
    if (!f) { free(str); return -1; }
    fputs(str, f);
    fclose(f);
    free(str);
    return 0;
}

/* ── Default config ─────────────────────────────────────────────────── */

int config_write_default(const char *path) {
    AppConfig *cfg = calloc(1, sizeof(AppConfig));
    if (!cfg) return -1;

    /* Server 1: 指令通道 */
    LocalServer *s = &cfg->local_servers[cfg->server_count++];
    snprintf(s->name,       NAME_LEN,  "指令通道");
    snprintf(s->auth_token, TOKEN_LEN, "Xy7z9A2b3C4d5E6fG7h8I9j0KlMnOpQr");
    s->port = 57986;

    /* Server 2: 音视频流通道 */
    s = &cfg->local_servers[cfg->server_count++];
    snprintf(s->name,       NAME_LEN,  "音视频流通道");
    snprintf(s->auth_token, TOKEN_LEN, "Xy7z9A2b3C4d5E6fG7h8I9j0KlMnOpQr");
    s->port = 57987; s->enable_js = 1; s->js_max_mem = 128LL*1024*1024;

    StreamConfig *sc = &s->streams[s->stream_count++];
    snprintf(sc->name, NAME_LEN, "STREAM-VIDEO");
    snprintf(sc->subjects[sc->subject_count++], SUBJECT_LEN, "cam.>");
    sc->max_bytes = 96LL*1024*1024;

    sc = &s->streams[s->stream_count++];
    snprintf(sc->name, NAME_LEN, "STREAM-AUDIO");
    snprintf(sc->subjects[sc->subject_count++], SUBJECT_LEN, "audio.>");
    sc->max_bytes = 16LL*1024*1024;

    /* Channel mappings */
    struct { uint8_t id; const char *name; const char *pfx[2]; } defs[] = {
        {0x01, "视频流", {"video","cam"}},
        {0x02, "音频流", {"audio","mic"}},
        {0x03, "命令",   {"cmd","control"}},
        {0x04, "结果",   {"result","response"}},
    };
    for (int i = 0; i < 4; i++) {
        ChannelMapping *cm = &cfg->channel_mappings[cfg->mapping_count++];
        cm->id = defs[i].id;
        snprintf(cm->name, NAME_LEN, "%s", defs[i].name);
        snprintf(cm->topic_prefix[cm->prefix_count++], PREFIX_LEN, "%s", defs[i].pfx[0]);
        snprintf(cm->topic_prefix[cm->prefix_count++], PREFIX_LEN, "%s", defs[i].pfx[1]);
    }

    int ret = config_save(path, cfg);
    free(cfg);
    return ret;
}

void config_free(AppConfig *cfg) {
    free(cfg);
}
