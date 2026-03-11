#include "relay.h"
#include <sys/wait.h>

#define SERVICE_NAME "tcp-relay-bridge"
#define DEFAULT_CONFIG "/etc/tcp-relay-bridge/config.json"
#define DEFAULT_STATUS "/tmp/tcp-relay-bridge.status.json"

/* ── Utilities ──────────────────────────────────────────────────────── */

static int is_openwrt(void) {
    struct stat st;
    return stat("/etc/openwrt_release", &st) == 0;
}

static void clear_screen(void) {
    printf("\033[2J\033[H");
    fflush(stdout);
}

/* read trimmed line from stdin, returns 0 on EOF */
static int ask(const char *prompt, char *buf, size_t len) {
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(buf, (int)len, stdin)) return 0;
    size_t n = strlen(buf);
    while (n > 0 && (buf[n-1] == '\n' || buf[n-1] == '\r' || buf[n-1] == ' '))
        buf[--n] = '\0';
    return 1;
}

static int ask_int(const char *prompt, int def) {
    char buf[256];
    if (!ask(prompt, buf, sizeof(buf)) || buf[0] == '\0') return def;
    return atoi(buf);
}

/* ══════════════════════════════════════════════════════════════════════
   Service management
   ══════════════════════════════════════════════════════════════════════ */

static void write_openwrt_init(const char *exe_path) {
    FILE *f = fopen("/etc/init.d/" SERVICE_NAME, "w");
    if (!f) { perror("fopen /etc/init.d/"SERVICE_NAME); return; }
    fprintf(f,
        "#!/bin/sh /etc/rc.common\n"
        "USE_PROCD=1\nSTART=99\nSTOP=10\n\n"
        "start_service() {\n"
        "    [ ! -f '%s' ] && mkdir -p /etc/tcp-relay-bridge && "
             "%s --init-config '%s'\n"
        "    procd_open_instance\n"
        "    procd_set_param command '%s'"
             " --config '%s' --status-file '%s'\n"
        "    procd_set_param cwd /etc/tcp-relay-bridge\n"
        "    procd_set_param respawn 3600 5 0\n"
        "    procd_set_param stdout 1\n"
        "    procd_set_param stderr 1\n"
        "    procd_set_param file '%s'\n"
        "    procd_close_instance\n"
        "}\n"
        "stop_service() { rm -f '%s'; }\n"
        "reload_service() { stop; start; }\n"
        "service_triggers() { procd_add_reload_trigger '%s'; }\n",
        DEFAULT_CONFIG, exe_path, DEFAULT_CONFIG,
        exe_path, DEFAULT_CONFIG, DEFAULT_STATUS,
        DEFAULT_CONFIG, DEFAULT_STATUS, DEFAULT_CONFIG);
    fclose(f);
    chmod("/etc/init.d/" SERVICE_NAME, 0755);
    system("/etc/init.d/" SERVICE_NAME " enable");
    printf("✅ OpenWrt 服务已安装\n");
    printf("   /etc/init.d/" SERVICE_NAME " start\n");
}

static void write_systemd_unit(const char *exe_path) {
    FILE *f = fopen("/etc/systemd/system/" SERVICE_NAME ".service", "w");
    if (!f) { perror("fopen systemd unit"); return; }
    fprintf(f,
        "[Unit]\nDescription=TCP Relay Bridge\nAfter=network.target\n\n"
        "[Service]\nType=simple\nWorkingDirectory=/etc/tcp-relay-bridge\n"
        "ExecStart=%s --config %s --status-file %s\n"
        "Restart=always\nRestartSec=5\n\n"
        "[Install]\nWantedBy=multi-user.target\n",
        exe_path, DEFAULT_CONFIG, DEFAULT_STATUS);
    fclose(f);
    system("systemctl daemon-reload");
    system("systemctl enable " SERVICE_NAME);
    printf("✅ Systemd 服务已安装\n");
}

void install_service(void) {
    char exe[512] = "";
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe)-1);
    if (n > 0) exe[n] = '\0';
    else snprintf(exe, sizeof(exe), "/usr/bin/" SERVICE_NAME);

    if (is_openwrt()) write_openwrt_init(exe);
    else              write_systemd_unit(exe);
}

void uninstall_service(void) {
    if (is_openwrt()) {
        system("/etc/init.d/" SERVICE_NAME " stop 2>/dev/null");
        system("/etc/init.d/" SERVICE_NAME " disable 2>/dev/null");
        unlink("/etc/init.d/" SERVICE_NAME);
        printf("✅ OpenWrt 服务已卸载\n");
    } else {
        system("systemctl stop "    SERVICE_NAME " 2>/dev/null");
        system("systemctl disable " SERVICE_NAME " 2>/dev/null");
        unlink("/etc/systemd/system/" SERVICE_NAME ".service");
        system("systemctl daemon-reload");
        printf("✅ Systemd 服务已卸载\n");
    }
}

void start_service(void) {
    if (is_openwrt()) system("/etc/init.d/" SERVICE_NAME " start");
    else              system("systemctl start " SERVICE_NAME);
}

void stop_service(void) {
    if (is_openwrt()) system("/etc/init.d/" SERVICE_NAME " stop");
    else              system("systemctl stop "  SERVICE_NAME);
}

/* ══════════════════════════════════════════════════════════════════════
   Interactive menu
   ══════════════════════════════════════════════════════════════════════ */

static AppConfig *g_cfg  = NULL;
static char       g_path[512] = "";

static void print_status(void) {
    printf("\n【🏠 本地服务器】\n");
    if (!g_cfg->server_count) { printf("   (暂无)\n"); }
    for (int i = 0; i < g_cfg->server_count; i++) {
        LocalServer *s = &g_cfg->local_servers[i];
        printf("   [%d] %s  Port:%d  JS:%s  Token:%.16s...\n",
               i+1, s->name, s->port,
               s->enable_js ? "ON" : "OFF",
               s->auth_token);
    }

    printf("\n【🎯 通道映射】\n");
    if (!g_cfg->mapping_count) { printf("   (暂无)\n"); }
    for (int i = 0; i < g_cfg->mapping_count; i++) {
        ChannelMapping *m = &g_cfg->channel_mappings[i];
        printf("   [%d] 0x%02X - %s (前缀:", i+1, m->id, m->name);
        for (int j = 0; j < m->prefix_count; j++)
            printf(" %s", m->topic_prefix[j]);
        printf(")\n");
    }

    printf("\n【🌏 远程任务】\n");
    int idx = 1;
    for (int i = 0; i < g_cfg->pull_count; i++, idx++) {
        RemoteTask *t = &g_cfg->remote_pulls[i];
        printf("   [%d] 📥 Pull: %s (Topics: %d)\n", idx, t->url, t->topic_count);
    }
    for (int i = 0; i < g_cfg->push_count; i++, idx++) {
        RemoteTask *t = &g_cfg->remote_pushs[i];
        printf("   [%d] 📤 Push: %s (Topics: %d)\n", idx, t->url, t->topic_count);
    }
    if (idx == 1) printf("   (暂无)\n");
}

/* ── Manage local servers ─────────────────────────────────────────── */

static void manage_servers(void) {
    char buf[256];
    for (;;) {
        clear_screen();
        printf("=== 🏠 本地服务器管理 ===\n\n");
        for (int i = 0; i < g_cfg->server_count; i++) {
            LocalServer *s = &g_cfg->local_servers[i];
            printf("   [%d] %s  Port:%d  JS:%s\n",
                   i+1, s->name, s->port, s->enable_js ? "ON" : "OFF");
        }
        printf("\n1. 新增  2. 编辑  3. 删除  0. 返回\n");
        if (!ask("👉 ", buf, sizeof(buf))) return;

        if (strcmp(buf, "0") == 0) return;

        else if (strcmp(buf, "1") == 0) {
            if (g_cfg->server_count >= MAX_SERVERS) { printf("❌ 已达最大数量\n"); sleep(1); continue; }
            LocalServer *s = &g_cfg->local_servers[g_cfg->server_count];
            memset(s, 0, sizeof(*s));
            ask("服务器名称: ",  s->name,       NAME_LEN);
            s->port = ask_int("监听端口: ", 0);
            if (s->port <= 0 || s->port > 65535) { printf("❌ 端口无效\n"); sleep(1); continue; }
            ask("认证Token (留空用默认): ", buf, sizeof(buf));
            snprintf(s->auth_token, TOKEN_LEN, "%s",
                     buf[0] ? buf : "Xy7z9A2b3C4d5E6fG7h8I9j0KlMnOpQr");
            ask("启用JetStream (y/n): ", buf, sizeof(buf));
            s->enable_js = (buf[0]=='y' || buf[0]=='Y');
            if (s->enable_js) {
                int mb = ask_int("最大内存(MB, 默认64): ", 64);
                s->js_max_mem = (int64_t)mb * 1024 * 1024;
            }
            g_cfg->server_count++;
            printf("✅ 已添加\n"); sleep(1);

        } else if (strcmp(buf, "2") == 0) {
            int idx = ask_int("序号: ", 0) - 1;
            if (idx < 0 || idx >= g_cfg->server_count) { printf("❌ 无效\n"); sleep(1); continue; }
            LocalServer *s = &g_cfg->local_servers[idx];
            printf("当前: %s (Port:%d)\n", s->name, s->port);
            ask("新名称(留空保持): ", buf, sizeof(buf));
            if (buf[0]) snprintf(s->name, NAME_LEN, "%s", buf);
            ask("新Token(留空保持): ", buf, sizeof(buf));
            if (buf[0]) snprintf(s->auth_token, TOKEN_LEN, "%s", buf);
            printf("✅ 已修改\n"); sleep(1);

        } else if (strcmp(buf, "3") == 0) {
            int idx = ask_int("序号: ", 0) - 1;
            if (idx < 0 || idx >= g_cfg->server_count) { printf("❌ 无效\n"); sleep(1); continue; }
            /* shift array */
            for (int i = idx; i < g_cfg->server_count - 1; i++)
                g_cfg->local_servers[i] = g_cfg->local_servers[i+1];
            g_cfg->server_count--;
            printf("✅ 已删除\n"); sleep(1);
        }
    }
}

/* ── Manage JetStream streams ─────────────────────────────────────── */

static void manage_streams(void) {
    char buf[256];
    if (!g_cfg->server_count) { printf("❌ 暂无服务器\n"); sleep(2); return; }

    clear_screen();
    printf("=== 选择服务器 ===\n");
    for (int i = 0; i < g_cfg->server_count; i++)
        printf("[%d] %s (Port:%d)\n", i+1, g_cfg->local_servers[i].name, g_cfg->local_servers[i].port);
    int sidx = ask_int("序号(0返回): ", 0) - 1;
    if (sidx < 0 || sidx >= g_cfg->server_count) return;

    LocalServer *s = &g_cfg->local_servers[sidx];
    if (!s->enable_js) { printf("⚠️  该服务器未启用JetStream\n"); sleep(2); return; }

    for (;;) {
        clear_screen();
        printf("=== 🌊 %s 的流 ===\n\n", s->name);
        for (int i = 0; i < s->stream_count; i++) {
            StreamConfig *sc = &s->streams[i];
            printf("  [%d] %s  Subjects:", i+1, sc->name);
            for (int j = 0; j < sc->subject_count; j++) printf(" %s", sc->subjects[j]);
            printf("  Size:%lldMB\n", (long long)(sc->max_bytes/1024/1024));
        }
        printf("\n1. 新增  2. 删除  0. 返回\n");
        if (!ask("👉 ", buf, sizeof(buf))) return;
        if (strcmp(buf, "0") == 0) return;

        if (strcmp(buf, "1") == 0) {
            if (s->stream_count >= MAX_STREAMS) { printf("❌ 已达最大数量\n"); sleep(1); continue; }
            StreamConfig *sc = &s->streams[s->stream_count];
            memset(sc, 0, sizeof(*sc));
            ask("流名称(如 STREAM-VIDEO): ", sc->name, NAME_LEN);
            ask("主题列表(逗号分隔, 如 cam.>,video.>): ", buf, sizeof(buf));
            /* parse comma-separated subjects */
            char *tok = strtok(buf, ",");
            while (tok && sc->subject_count < MAX_SUBJECTS) {
                while (*tok == ' ') tok++;
                snprintf(sc->subjects[sc->subject_count++], SUBJECT_LEN, "%s", tok);
                tok = strtok(NULL, ",");
            }
            int mb = ask_int("最大容量(MB): ", 64);
            sc->max_bytes = (int64_t)mb * 1024 * 1024;
            s->stream_count++;
            printf("✅ 已添加\n"); sleep(1);

        } else if (strcmp(buf, "2") == 0) {
            int idx = ask_int("序号: ", 0) - 1;
            if (idx < 0 || idx >= s->stream_count) { printf("❌ 无效\n"); sleep(1); continue; }
            for (int i = idx; i < s->stream_count - 1; i++)
                s->streams[i] = s->streams[i+1];
            s->stream_count--;
            printf("✅ 已删除\n"); sleep(1);
        }
    }
}

/* ── Manage channel mappings ──────────────────────────────────────── */

static void manage_channels(void) {
    char buf[256];
    for (;;) {
        clear_screen();
        printf("=== 🎯 通道映射管理 ===\n\n");
        for (int i = 0; i < g_cfg->mapping_count; i++) {
            ChannelMapping *m = &g_cfg->channel_mappings[i];
            printf("  [%d] 0x%02X - %s  前缀:", i+1, m->id, m->name);
            for (int j = 0; j < m->prefix_count; j++) printf(" %s", m->topic_prefix[j]);
            printf("\n");
        }
        printf("\n1. 新增  2. 编辑  3. 删除  0. 返回\n");
        if (!ask("👉 ", buf, sizeof(buf))) return;
        if (strcmp(buf, "0") == 0) return;

        if (strcmp(buf, "1") == 0) {
            if (g_cfg->mapping_count >= MAX_MAPPINGS) { printf("❌ 已达最大\n"); sleep(1); continue; }
            ChannelMapping *m = &g_cfg->channel_mappings[g_cfg->mapping_count];
            memset(m, 0, sizeof(*m));
            ask("通道ID(十六进制, 如 05): ", buf, sizeof(buf));
            unsigned int id = 0; sscanf(buf, "%x", &id);
            if (!id || id == 0xFF) { printf("❌ ID无效(01~FE)\n"); sleep(1); continue; }
            m->id = (uint8_t)id;
            ask("通道名称: ", m->name, NAME_LEN);
            ask("主题前缀(逗号分隔, 如 video,cam): ", buf, sizeof(buf));
            char *tok = strtok(buf, ",");
            while (tok && m->prefix_count < MAX_PREFIXES) {
                while (*tok == ' ') tok++;
                snprintf(m->topic_prefix[m->prefix_count++], PREFIX_LEN, "%s", tok);
                tok = strtok(NULL, ",");
            }
            g_cfg->mapping_count++;
            printf("✅ 已添加\n"); sleep(1);

        } else if (strcmp(buf, "2") == 0) {
            int idx = ask_int("序号: ", 0) - 1;
            if (idx < 0 || idx >= g_cfg->mapping_count) { printf("❌ 无效\n"); sleep(1); continue; }
            ChannelMapping *m = &g_cfg->channel_mappings[idx];
            printf("当前: 0x%02X - %s\n", m->id, m->name);
            ask("新名称(留空保持): ", buf, sizeof(buf));
            if (buf[0]) snprintf(m->name, NAME_LEN, "%s", buf);
            ask("新前缀列表(留空保持): ", buf, sizeof(buf));
            if (buf[0]) {
                m->prefix_count = 0;
                char *tok = strtok(buf, ",");
                while (tok && m->prefix_count < MAX_PREFIXES) {
                    while (*tok == ' ') tok++;
                    snprintf(m->topic_prefix[m->prefix_count++], PREFIX_LEN, "%s", tok);
                    tok = strtok(NULL, ",");
                }
            }
            printf("✅ 已修改\n"); sleep(1);

        } else if (strcmp(buf, "3") == 0) {
            int idx = ask_int("序号: ", 0) - 1;
            if (idx < 0 || idx >= g_cfg->mapping_count) { printf("❌ 无效\n"); sleep(1); continue; }
            for (int i = idx; i < g_cfg->mapping_count - 1; i++)
                g_cfg->channel_mappings[i] = g_cfg->channel_mappings[i+1];
            g_cfg->mapping_count--;
            printf("✅ 已删除\n"); sleep(1);
        }
    }
}

/* ── Add remote task ──────────────────────────────────────────────── */

static void add_remote_task(int is_push) {
    char buf[256];
    clear_screen();
    printf("=== %s 新增 %s 任务 ===\n\n", is_push ? "📤" : "📥", is_push ? "Push" : "Pull");

    RemoteTask task; memset(&task, 0, sizeof(task));
    snprintf(task.name, NAME_LEN, "%s-task", is_push ? "push" : "pull");

    ask("远程地址(如 tcp://1.2.3.4:57987): ", buf, sizeof(buf));
    if (!buf[0]) return;
    if (strncmp(buf, "tcp://", 6) != 0) {
        snprintf(task.url, URL_LEN, "tcp://%s", buf);
    } else {
        snprintf(task.url, URL_LEN, "%s", buf);
    }

    ask("任务名称(留空用默认): ", buf, sizeof(buf));
    if (buf[0]) snprintf(task.name, NAME_LEN, "%s", buf);

    ask("认证Token(留空用默认): ", buf, sizeof(buf));
    snprintf(task.auth_token, TOKEN_LEN, "%s",
             buf[0] ? buf : "Xy7z9A2b3C4d5E6fG7h8I9j0KlMnOpQr");

    ask("主题列表(逗号分隔, 留空订阅所有): ", buf, sizeof(buf));
    if (buf[0]) {
        char *tok = strtok(buf, ",");
        while (tok && task.topic_count < MAX_TOPICS) {
            while (*tok == ' ') tok++;
            snprintf(task.topics[task.topic_count++], TOPIC_LEN, "%s", tok);
            tok = strtok(NULL, ",");
        }
    }

    task.bind_local_port = ask_int("绑定本地端口(留空0): ", 0);

    ask("使用JetStream (y/n): ", buf, sizeof(buf));
    task.use_remote_js = (buf[0]=='y' || buf[0]=='Y');

    if (is_push) {
        if (g_cfg->push_count < MAX_TASKS)
            g_cfg->remote_pushs[g_cfg->push_count++] = task;
        else { printf("❌ 已达最大\n"); sleep(1); return; }
    } else {
        if (g_cfg->pull_count < MAX_TASKS)
            g_cfg->remote_pulls[g_cfg->pull_count++] = task;
        else { printf("❌ 已达最大\n"); sleep(1); return; }
    }
    printf("✅ 已添加\n"); sleep(1);
}

/* ── Remove remote task ───────────────────────────────────────────── */

static void remove_remote_task(void) {
    clear_screen();
    printf("=== 🗑️  删除远程任务 ===\n\n");
    int idx = 1;
    for (int i = 0; i < g_cfg->pull_count; i++, idx++)
        printf("  [%d] 📥 Pull: %s\n", idx, g_cfg->remote_pulls[i].url);
    for (int i = 0; i < g_cfg->push_count; i++, idx++)
        printf("  [%d] 📤 Push: %s\n", idx, g_cfg->remote_pushs[i].url);
    if (idx == 1) { printf("  (暂无)\n"); sleep(2); return; }

    int del = ask_int("序号(0取消): ", 0);
    if (del <= 0) return;

    int pull_len = g_cfg->pull_count;
    int total    = pull_len + g_cfg->push_count;
    if (del > total) { printf("❌ 无效\n"); sleep(1); return; }

    if (del <= pull_len) {
        int ri = del - 1;
        for (int i = ri; i < g_cfg->pull_count - 1; i++)
            g_cfg->remote_pulls[i] = g_cfg->remote_pulls[i+1];
        g_cfg->pull_count--;
        printf("✅ Pull 任务已删除\n");
    } else {
        int ri = del - pull_len - 1;
        for (int i = ri; i < g_cfg->push_count - 1; i++)
            g_cfg->remote_pushs[i] = g_cfg->remote_pushs[i+1];
        g_cfg->push_count--;
        printf("✅ Push 任务已删除\n");
    }
    sleep(1);
}

/* ── Main menu ────────────────────────────────────────────────────── */

void run_interactive_menu(const char *config_path) {
    snprintf(g_path, sizeof(g_path), "%s", config_path);
    g_cfg = config_load(config_path);
    if (!g_cfg) {
        config_write_default(config_path);
        g_cfg = config_load(config_path);
    }
    if (!g_cfg) { fprintf(stderr, "❌ 无法加载配置\n"); return; }

    char buf[256];
    for (;;) {
        clear_screen();
        printf("=== 🚀 TCP Relay Bridge 配置工具 ===\n");
        print_status();
        printf("\n1. 🏠 管理本地服务器\n");
        printf("2. 🌊 管理 JetStream 流\n");
        printf("3. 🎯 管理通道映射\n");
        printf("4. 📥 新增 Pull 任务\n");
        printf("5. 📤 新增 Push 任务\n");
        printf("6. 🗑️  删除远程任务\n");
        printf("0. 💾 保存并退出\n");
        if (!ask("\n👉 选择: ", buf, sizeof(buf))) break;

        if      (strcmp(buf,"1")==0) manage_servers();
        else if (strcmp(buf,"2")==0) manage_streams();
        else if (strcmp(buf,"3")==0) manage_channels();
        else if (strcmp(buf,"4")==0) add_remote_task(0);
        else if (strcmp(buf,"5")==0) add_remote_task(1);
        else if (strcmp(buf,"6")==0) remove_remote_task();
        else if (strcmp(buf,"0")==0) {
            if (config_save(g_path, g_cfg) == 0) printf("✅ 配置已保存: %s\n", g_path);
            else printf("❌ 保存失败\n");
            sleep(1); break;
        }
    }
    config_free(g_cfg);
}

/* ══════════════════════════════════════════════════════════════════════
   Signal handler
   ══════════════════════════════════════════════════════════════════════ */

static Relay *g_relay = NULL;

static void on_signal(int sig) {
    (void)sig;
    if (g_relay) g_relay->stopping = 1;
    exit(0);
}

/* ══════════════════════════════════════════════════════════════════════
   main()
   ══════════════════════════════════════════════════════════════════════ */

static void usage(const char *argv0) {
    printf(
        "Usage: %s [options]\n"
        "  --config <path>       配置文件 (默认 " DEFAULT_CONFIG ")\n"
        "  --status-file <path>  状态文件 (默认 " DEFAULT_STATUS ")\n"
        "  --init-config <path>  生成默认配置后退出\n"
        "  --setup               交互配置菜单\n"
        "  --install             安装系统服务\n"
        "  --uninstall           卸载系统服务\n"
        "  --start               启动服务\n"
        "  --stop                停止服务\n"
        "  --help                显示此帮助\n",
        argv0);
}

int main(int argc, char *argv[]) {
    /* ignore SIGPIPE (broken socket writes) */
    signal(SIGPIPE, SIG_IGN);
    signal(SIGTERM, on_signal);
    signal(SIGINT,  on_signal);

    const char *config_path   = DEFAULT_CONFIG;
    const char *status_path   = DEFAULT_STATUS;
    const char *init_cfg_path = NULL;
    int mode_setup     = 0;
    int mode_install   = 0;
    int mode_uninstall = 0;
    int mode_start     = 0;
    int mode_stop      = 0;

    for (int i = 1; i < argc; i++) {
        if      (!strcmp(argv[i], "--config")       && i+1<argc) config_path   = argv[++i];
        else if (!strcmp(argv[i], "--status-file")  && i+1<argc) status_path   = argv[++i];
        else if (!strcmp(argv[i], "--init-config")  && i+1<argc) init_cfg_path = argv[++i];
        else if (!strcmp(argv[i], "--setup"))     mode_setup     = 1;
        else if (!strcmp(argv[i], "--install"))   mode_install   = 1;
        else if (!strcmp(argv[i], "--uninstall")) mode_uninstall = 1;
        else if (!strcmp(argv[i], "--start"))     mode_start     = 1;
        else if (!strcmp(argv[i], "--stop"))      mode_stop      = 1;
        else if (!strcmp(argv[i], "--help"))      { usage(argv[0]); return 0; }
    }

    if (init_cfg_path) {
        if (file_exists(init_cfg_path)) {
            printf("⚠️  配置已存在: %s\n", init_cfg_path);
            return 0;
        }
        if (config_write_default(init_cfg_path) == 0)
            printf("✅ 默认配置已写入: %s\n", init_cfg_path);
        else
            fprintf(stderr, "❌ 写入失败: %s\n", init_cfg_path);
        return 0;
    }

    if (mode_install)   { install_service();   return 0; }
    if (mode_uninstall) { uninstall_service(); return 0; }
    if (mode_start)     { start_service();     return 0; }
    if (mode_stop)      { stop_service();      return 0; }
    if (mode_setup)     { run_interactive_menu(config_path); return 0; }

    /* ── Normal run ─────────────────────────────────────────────── */
    if (!file_exists(config_path)) {
        printf("⚠️  配置不存在，生成默认配置: %s\n", config_path);
        if (config_write_default(config_path) != 0) {
            fprintf(stderr, "❌ 无法创建默认配置\n"); return 1;
        }
    }

    AppConfig *cfg = config_load(config_path);
    if (!cfg) { fprintf(stderr, "❌ 配置加载失败\n"); return 1; }

    printf("\n🚀 TCP Relay Bridge (C edition) v1.0\n");
    printf("   配置文件:   %s\n", config_path);
    printf("   状态文件:   %s\n", status_path);
    printf("   本地服务器: %d\n", cfg->server_count);
    printf("   Pull 任务:  %d\n", cfg->pull_count);
    printf("   Push 任务:  %d\n", cfg->push_count);
    printf("   通道映射:   %d\n\n", cfg->mapping_count);

    Relay *r = relay_new(cfg);
    if (!r) { fprintf(stderr, "❌ relay_new() 失败\n"); return 1; }
    g_relay = r;

    relay_run(r, status_path);   /* blocks */

    relay_free(r);
    config_free(cfg);
    return 0;
}
