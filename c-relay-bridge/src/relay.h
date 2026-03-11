#ifndef RELAY_H
#define RELAY_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <fcntl.h>

/* ── Protocol constants ─────────────────────────────────────────────── */
#define CHANNEL_AUTH    0xFF
#define CHANNEL_VIDEO   0x01
#define CHANNEL_AUDIO   0x02
#define CHANNEL_CMD     0x03
#define CHANNEL_RESULT  0x04

#define MAX_FRAME_SIZE   (10 * 1024 * 1024)
#define MAX_TOPIC_LEN    255
#define AUTH_TIMEOUT_SEC 10
#define SEND_QUEUE_CAP   1000
#define RECONNECT_SEC    5
#define STATUS_INTERVAL  5

/* ── Config array limits ────────────────────────────────────────────── */
#define MAX_SERVERS   8
#define MAX_STREAMS   16
#define MAX_TASKS     16
#define MAX_MAPPINGS  32
#define MAX_TOPICS    32
#define MAX_PREFIXES  16
#define MAX_SUBJECTS  16
#define MAX_CLIENTS   512
#define TOKEN_LEN     128
#define NAME_LEN      64
#define URL_LEN       256
#define ADDR_LEN      64
#define TOPIC_LEN     128
#define PREFIX_LEN    64
#define SUBJECT_LEN   128

/* ── Logging ────────────────────────────────────────────────────────── */
#define LOG(fmt, ...) do { \
    time_t _t = time(NULL); struct tm _tm; localtime_r(&_t, &_tm); \
    printf("[%02d:%02d:%02d] " fmt "\n", \
           _tm.tm_hour, _tm.tm_min, _tm.tm_sec, ##__VA_ARGS__); \
    fflush(stdout); \
} while(0)

/* ── Big-endian helpers ─────────────────────────────────────────────── */
static inline uint32_t be32_read(const uint8_t *p) {
    return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|
           ((uint32_t)p[2]<<8)|(uint32_t)p[3];
}
static inline void be32_write(uint8_t *p, uint32_t v) {
    p[0]=(v>>24)&0xFF; p[1]=(v>>16)&0xFF;
    p[2]=(v>>8)&0xFF;  p[3]=v&0xFF;
}

/* ══════════════════════════════════════════════════════════════════════
   Config structures  (match Go JSON layout exactly)
   ══════════════════════════════════════════════════════════════════════ */
typedef struct {
    char    name[NAME_LEN];
    char    subjects[MAX_SUBJECTS][SUBJECT_LEN];
    int     subject_count;
    int64_t max_bytes;
} StreamConfig;

typedef struct {
    char         name[NAME_LEN];
    int          port;
    int          enable_js;
    int64_t      js_max_mem;
    char         auth_token[TOKEN_LEN];
    StreamConfig streams[MAX_STREAMS];
    int          stream_count;
} LocalServer;

typedef struct {
    char name[NAME_LEN];
    char url[URL_LEN];
    char topics[MAX_TOPICS][TOPIC_LEN];
    int  topic_count;
    int  bind_local_port;
    int  use_remote_js;
    char auth_token[TOKEN_LEN];
} RemoteTask;

typedef struct {
    uint8_t id;
    char    name[NAME_LEN];
    char    topic_prefix[MAX_PREFIXES][PREFIX_LEN];
    int     prefix_count;
} ChannelMapping;

typedef struct {
    LocalServer    local_servers[MAX_SERVERS];
    int            server_count;
    RemoteTask     remote_pulls[MAX_TASKS];
    int            pull_count;
    RemoteTask     remote_pushs[MAX_TASKS];
    int            push_count;
    ChannelMapping channel_mappings[MAX_MAPPINGS];
    int            mapping_count;
} AppConfig;

/* ══════════════════════════════════════════════════════════════════════
   Send queue
   ══════════════════════════════════════════════════════════════════════ */
typedef struct SendItem {
    uint8_t        *data;
    size_t          len;
    struct SendItem *next;
} SendItem;

/* ══════════════════════════════════════════════════════════════════════
   Client: one per connected socket (peer or bridge)
   ══════════════════════════════════════════════════════════════════════ */
typedef struct Client {
    int    fd;
    char   addr[ADDR_LEN];
    int    authenticated;
    int    is_bridge;
    char   bridge_name[NAME_LEN];

    /* subscriptions: bit per channel (0-255) */
    uint8_t subscribed[32];   /* bit i set ↔ channel i subscribed */

    /* per-channel topic filters (NULL = accept all) */
    char  **topic_filters[256];
    int     filter_count[256];

    /* send queue */
    pthread_mutex_t send_mu;
    pthread_cond_t  send_cv;
    SendItem       *send_head;
    SendItem       *send_tail;
    int             send_count;

    /* lifecycle */
    pthread_mutex_t close_mu;
    volatile int    closing;
    pthread_t       recv_tid;
    pthread_t       send_tid;

    struct Relay   *relay;
} Client;

/* channel subscription helpers */
static inline void client_subscribe_set(Client *c, uint8_t ch)
    { c->subscribed[ch/8] |= (1<<(ch%8)); }
static inline int  client_is_subscribed(const Client *c, uint8_t ch)
    { return (c->subscribed[ch/8] >> (ch%8)) & 1; }

/* ══════════════════════════════════════════════════════════════════════
   Relay server
   ══════════════════════════════════════════════════════════════════════ */
typedef struct {
    Client **list;
    int      count;
    int      cap;
} SubList;

typedef struct Relay {
    AppConfig *config;

    pthread_rwlock_t clients_lock;
    Client          *clients[MAX_CLIENTS];
    int              client_count;

    pthread_rwlock_t subs_lock;
    SubList          subscribers[256];

    pthread_mutex_t  stats_mu;
    uint64_t         rx_frames[256];
    uint64_t         tx_frames[256];
    uint64_t         dropped[256];
    int              clients_cnt;
    int              bridges_cnt;

    time_t           start_time;
    volatile int     stopping;
} Relay;

/* ── Bridge thread arg ──────────────────────────────────────────────── */
typedef struct {
    Relay      *relay;
    RemoteTask *task;
    const char *mode;   /* "Pull" or "Push" */
} BridgeArg;

/* ── Local server listener arg ─────────────────────────────────────── */
typedef struct {
    Relay       *relay;
    LocalServer *server;
} ListenerArg;

/* ══════════════════════════════════════════════════════════════════════
   Function declarations
   ══════════════════════════════════════════════════════════════════════ */

/* config.c */
AppConfig *config_load(const char *path);
int        config_save(const char *path, const AppConfig *cfg);
int        config_write_default(const char *path);
void       config_free(AppConfig *cfg);
int        file_exists(const char *path);
int        ensure_dir(const char *path);

/* relay.c */
Relay *relay_new(AppConfig *cfg);
void   relay_free(Relay *r);
void   relay_run(Relay *r, const char *status_path);   /* blocks */

/* Called from client threads: */
void   relay_add_client(Relay *r, Client *c);
void   relay_remove_client(Relay *r, Client *c);
void   relay_subscribe(Relay *r, Client *c, uint8_t ch,
                       const char **topics, int ntopics);
void   relay_broadcast(Relay *r, uint8_t ch, const char *topic,
                       const uint8_t *data, size_t data_len, Client *sender);

/* client helpers (relay.c) */
Client *client_new(int fd, const char *addr, Relay *r);
void    client_free(Client *c);
void    client_close(Client *c);
int     client_enqueue(Client *c, const uint8_t *buf, size_t len);
int     client_matches_topic(Client *c, uint8_t ch, const char *topic);

/* status writer (relay.c) */
void    relay_write_status(Relay *r, const char *path);

/* main.c */
void run_interactive_menu(const char *config_path);
void install_service(void);
void uninstall_service(void);
void start_service(void);
void stop_service(void);

#endif /* RELAY_H */
