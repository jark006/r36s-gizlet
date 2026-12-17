#define _GNU_SOURCE
#include "config.h"
#include "evdev.h"
#include "raylib.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define DEFAULT_SERVICE_ID "io.github.jark006.remote-ops"
#ifndef RO_VERSION
#define RO_VERSION "dev"
#endif

enum { LANG_EN = 0, LANG_ZH = 1 };

enum StrId {
    S_TITLE,
    S_SUBTITLE,
    S_STATUS,
    S_RUNNING,
    S_STOPPED,
    S_UNKNOWN,
    S_START,
    S_STOP,
    S_RESTART,
    S_PORT,
    S_PSK,
    S_PSK_DEFAULT,
    S_PSK_CUSTOM,
    S_GUIDE,
    S_EXIT,
    S_HINT_MAIN,
    S_HINT_GUIDE,
    S_GUIDE_TITLE,
    S_GUIDE_STEP1,
    S_GUIDE_URL,
    S_GUIDE_STEP2,
    S_GUIDE_IP_HINT,
    S_GUIDE_STEP3,
    S_GUIDE_STEP4,
    S_HINT_EDIT,
    S_EDIT_PORT,
    S_EDIT_PSK,
    S_PSK_HINT,
    S_PORT_HINT,
    S_DEL,
    S_CLEAR,
    S_CANCEL,
    S_OK,
    S_SAVED,
    S_SAVED_RESTART,
    S_STARTED,
    S_STOPPED_MSG,
    S_RESTARTED,
    S_ERR_CMD,
    S_ERR_PORT,
    S_ERR_LONG,
    S_COUNT
};

static const char *const kStr[S_COUNT][2] = {
    [S_TITLE] = {"RemoteOps Agent", "RemoteOps 代理"},
    [S_SUBTITLE] = {"Background service settings", "后台服务设置"},
    [S_STATUS] = {"Service status", "服务状态"},
    [S_RUNNING] = {"Running", "运行中"},
    [S_STOPPED] = {"Stopped", "已停止"},
    [S_UNKNOWN] = {"Unknown", "未知"},
    [S_START] = {"Start service", "启动服务"},
    [S_STOP] = {"Stop service", "停止服务"},
    [S_RESTART] = {"Restart service", "重启服务"},
    [S_PORT] = {"Listen port", "监听端口"},
    [S_PSK] = {"Connection key", "连接密钥"},
    [S_PSK_DEFAULT] = {"Default (built-in)", "默认（内置）"},
    [S_PSK_CUSTOM] = {"Custom", "自定义"},
    [S_GUIDE] = {"Setup guide", "使用说明"},
    [S_EXIT] = {"Exit settings", "退出设置"},
    [S_HINT_MAIN] = {"D-pad Select  A Confirm  B Back", "方向键 选择  A 确认  B 返回"},
    [S_HINT_GUIDE] = {"B Back", "B 返回"},
    [S_GUIDE_TITLE] = {"Connect a RemoteOps proxy", "连接 RemoteOps 代理"},
    [S_GUIDE_STEP1] = {"1. Install the matching RemoteOps Proxy on your computer:", "1. 在电脑上安装对应系统的 RemoteOps Proxy："},
    [S_GUIDE_URL] = {"https://github.com/jark006/RemoteOps", "https://github.com/jark006/RemoteOps"},
    [S_GUIDE_STEP2] = {"2. Start the proxy and connect to this device:", "2. 启动代理并连接本机："},
    [S_GUIDE_IP_HINT] = {"(replace <device-ip> with this handheld's IP)", "（将 <device-ip> 替换为掌机 IP，端口同上）"},
    [S_GUIDE_STEP3] = {"3. Add --psk to the proxy if a custom connection key is set.", "3. 如设置了自定义连接密钥，在代理参数中追加 --psk。"},
    [S_GUIDE_STEP4] = {"4. Control this handheld through the proxy's MCP tools.", "4. 通过代理的 MCP 工具访问和操作掌机。"},
    [S_HINT_EDIT] = {"D-pad Move  A Enter  B Cancel", "方向键 移动  A 输入  B 取消"},
    [S_EDIT_PORT] = {"Edit listen port", "编辑监听端口"},
    [S_EDIT_PSK] = {"Edit connection key", "编辑连接密钥"},
    [S_PSK_HINT] = {"Leave empty to use the built-in key", "留空则使用内置默认密钥"},
    [S_PORT_HINT] = {"Port range 1024-65535", "端口范围 1024-65535"},
    [S_DEL] = {"DEL", "删除"},
    [S_CLEAR] = {"Clear", "清空"},
    [S_CANCEL] = {"Cancel", "取消"},
    [S_OK] = {"OK", "确定"},
    [S_SAVED] = {"Saved; applies on next start", "已保存，下次启动生效"},
    [S_SAVED_RESTART] = {"Saved and restarted service", "已保存并重启服务"},
    [S_STARTED] = {"Service started", "服务已启动"},
    [S_STOPPED_MSG] = {"Service stopped", "服务已停止"},
    [S_RESTARTED] = {"Service restarted", "服务已重启"},
    [S_ERR_CMD] = {"Action failed", "操作失败"},
    [S_ERR_PORT] = {"Invalid port (1024-65535)", "端口无效（1024-65535）"},
    [S_ERR_LONG] = {"Input too long", "输入过长"},
};

static const char *tr(int zh, enum StrId id)
{
    return kStr[id][zh ? LANG_ZH : LANG_EN];
}

static const char *const kPskRows[4] = {
    "abcdefghij",
    "klmnopqrst",
    "uvwxyz0123",
    "456789-_.",
};
static const char *const kPortRows[1] = {
    "0123456789",
};

enum Key {
    K_NONE = 0,
    K_UP,
    K_DOWN,
    K_LEFT,
    K_RIGHT,
    K_A,
    K_B,
};

enum Mode { MODE_MAIN, MODE_KEYBOARD, MODE_GUIDE };
enum KbMode { KB_PORT, KB_PSK };
enum ToastKind { TOAST_NONE, TOAST_OK, TOAST_ERR };
enum ActKind { ACT_WAIT, ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_A, ACT_B, ACT_SHOT, ACT_QUIT };

struct ScriptAction {
    enum ActKind kind;
    int wait;
    char arg[256];
};

struct App {
    int zh;
    int swap_ab;
    char service_id[128];
    char config_path[600];
    struct ro_config cfg;
    int running;
    int pid;
    int focus;
    enum Mode mode;
    enum KbMode kb_mode;
    char buf[RO_PSK_MAX];
    int kb_row;
    int kb_col;
    char toast[256];
    enum ToastKind toast_kind;
    int toast_frames;
    Font font_body;
    Font font_title;
    int have_font;
    int exit_requested;
    int frames;
    struct ro_evdev pad;
    struct ScriptAction script[128];
    int script_count;
    int script_index;
    int script_wait;
    int script_quit;
    int pending_shot;
    char shot_path[256];
    int self_test;
    int script_file_used;
};

static void set_toast(struct App *a, const char *text, enum ToastKind kind)
{
    snprintf(a->toast, sizeof(a->toast), "%s", text);
    a->toast_kind = kind;
    a->toast_frames = 120;
}

static int run_capture(const char *cmd, char *out, size_t out_len)
{
    if (out_len > 0) {
        out[0] = '\0';
    }
    FILE *f = popen(cmd, "r");
    if (f == NULL) {
        return -1;
    }
    size_t used = 0;
    char chunk[256];
    while (fgets(chunk, sizeof(chunk), f) != NULL) {
        if (used + 1 < out_len) {
            size_t n = strlen(chunk);
            if (used + n >= out_len) {
                n = out_len - 1 - used;
            }
            memcpy(out + used, chunk, n);
            used += n;
            out[used] = '\0';
        }
    }
    int status = pclose(f);
    if (status == -1) {
        return -1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int parse_net_tcp(const char *path, int port)
{
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        return 0;
    }
    char line[256];
    if (fgets(line, sizeof(line), f) == NULL) {
        fclose(f);
        return 0;
    }
    int found = 0;
    while (fgets(line, sizeof(line), f) != NULL) {
        char local[64];
        unsigned state = 0;
        if (sscanf(line, "%*s %63s %*s %x", local, &state) != 2) {
            continue;
        }
        if (state != 0x0A) {
            continue;
        }
        char *colon = strrchr(local, ':');
        if (colon == NULL) {
            continue;
        }
        unsigned p = 0;
        if (sscanf(colon + 1, "%x", &p) == 1 && (int)p == port) {
            found = 1;
            break;
        }
    }
    fclose(f);
    return found;
}

static int port_listening(int port)
{
    return parse_net_tcp("/proc/net/tcp", port) || parse_net_tcp("/proc/net/tcp6", port);
}

static void refresh_status(struct App *a)
{
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "LC_ALL=C gizlet service status %s 2>&1", a->service_id);
    char out[1024];
    int rc = run_capture(cmd, out, sizeof(out));
    a->running = 0;
    a->pid = 0;
    int known = 0;
    if (rc == 0) {
        const char *state = strstr(out, "state: ");
        if (state != NULL) {
            state += 7;
            known = 1;
            if (strncmp(state, "running", 7) == 0 || strncmp(state, "active", 6) == 0 ||
                strncmp(state, "starting", 8) == 0 || strncmp(state, "restarting", 10) == 0) {
                a->running = 1;
            }
            const char *pid = strstr(state, "(pid ");
            if (pid != NULL) {
                a->pid = atoi(pid + 5);
            }
        }
    }
    if (!known) {
        int port = ro_config_get_port(&a->cfg);
        if (port > 0) {
            a->running = port_listening(port);
        }
    }
}

static void service_action(struct App *a, const char *verb, enum StrId ok_id)
{
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "LC_ALL=C gizlet service %s %s 2>&1", verb, a->service_id);
    char out[512];
    int rc = run_capture(cmd, out, sizeof(out));
    if (rc != 0) {
        while (*out == '\n' || *out == ' ') {
            memmove(out, out + 1, strlen(out));
        }
        for (size_t i = strlen(out); i > 0 && (out[i - 1] == '\n' || out[i - 1] == '\r'); i--) {
            out[i - 1] = '\0';
        }
        char fallback[128];
        snprintf(fallback, sizeof(fallback), "%s", tr(a->zh, S_ERR_CMD));
        set_toast(a, out[0] != '\0' ? out : fallback, TOAST_ERR);
    } else {
        set_toast(a, tr(a->zh, ok_id), TOAST_OK);
    }
    refresh_status(a);
}

static void apply_config_change(struct App *a)
{
    int was_running = a->running;
    char err[256];
    if (ro_config_save_file(a->config_path, &a->cfg, err, sizeof(err)) != 0) {
        set_toast(a, err, TOAST_ERR);
        return;
    }
    if (was_running) {
        service_action(a, "restart", S_SAVED_RESTART);
    } else {
        set_toast(a, tr(a->zh, S_SAVED), TOAST_OK);
        refresh_status(a);
    }
}

static int kb_char_rows(enum KbMode mode)
{
    return mode == KB_PORT ? 1 : 4;
}

static const char *kb_cell(enum KbMode mode, int row, int col)
{
    const char *rows = mode == KB_PORT ? kPortRows[row] : kPskRows[row];
    return &rows[col];
}

static void open_keyboard(struct App *a, enum KbMode mode)
{
    a->mode = MODE_KEYBOARD;
    a->kb_mode = mode;
    a->kb_row = 0;
    a->kb_col = 0;
    if (mode == KB_PORT) {
        int port = ro_config_get_port(&a->cfg);
        snprintf(a->buf, sizeof(a->buf), "%d", port > 0 ? port : RO_DEFAULT_PORT);
    } else {
        snprintf(a->buf, sizeof(a->buf), "%s", a->cfg.psk);
    }
}

static void kb_activate(struct App *a)
{
    int rows = kb_char_rows(a->kb_mode);
    if (a->kb_row < rows) {
        const char *cell = kb_cell(a->kb_mode, a->kb_row, a->kb_col);
        size_t len = strlen(a->buf);
        size_t limit = a->kb_mode == KB_PORT ? 5 : 127;
        if (len >= limit) {
            set_toast(a, tr(a->zh, S_ERR_LONG), TOAST_ERR);
            return;
        }
        a->buf[len] = cell[0];
        a->buf[len + 1] = '\0';
        return;
    }
    switch (a->kb_col) {
    case 0: {
        size_t len = strlen(a->buf);
        if (len > 0) {
            a->buf[len - 1] = '\0';
        }
        break;
    }
    case 1:
        a->buf[0] = '\0';
        break;
    case 2:
        a->mode = MODE_MAIN;
        break;
    case 3:
        if (a->kb_mode == KB_PORT) {
            if (a->buf[0] == '\0') {
                set_toast(a, tr(a->zh, S_ERR_PORT), TOAST_ERR);
                return;
            }
            int port = atoi(a->buf);
            if (!ro_config_valid_port(port)) {
                set_toast(a, tr(a->zh, S_ERR_PORT), TOAST_ERR);
                return;
            }
            ro_config_set_port(&a->cfg, port);
        } else {
            if (strlen(a->buf) >= RO_PSK_MAX) {
                set_toast(a, tr(a->zh, S_ERR_LONG), TOAST_ERR);
                return;
            }
            snprintf(a->cfg.psk, sizeof(a->cfg.psk), "%s", a->buf);
        }
        char err[256];
        if (ro_config_validate(&a->cfg, err, sizeof(err)) != 0) {
            set_toast(a, err, TOAST_ERR);
            return;
        }
        a->mode = MODE_MAIN;
        apply_config_change(a);
        break;
    default:
        break;
    }
}

static void activate_main(struct App *a)
{
    switch (a->focus) {
    case 0:
        if (a->running) {
            service_action(a, "stop", S_STOPPED_MSG);
        } else {
            service_action(a, "start", S_STARTED);
        }
        break;
    case 1:
        service_action(a, "restart", S_RESTARTED);
        break;
    case 2:
        open_keyboard(a, KB_PORT);
        break;
    case 3:
        open_keyboard(a, KB_PSK);
        break;
    case 4:
        a->mode = MODE_GUIDE;
        break;
    case 5:
    default:
        a->exit_requested = 1;
        break;
    }
}

static void handle_key(struct App *a, int key)
{
    if (a->mode == MODE_MAIN) {
        switch (key) {
        case K_UP:
            a->focus = (a->focus + 5) % 6;
            break;
        case K_DOWN:
            a->focus = (a->focus + 1) % 6;
            break;
        case K_A:
            activate_main(a);
            break;
        case K_B:
            a->exit_requested = 1;
            break;
        default:
            break;
        }
        return;
    }
    if (a->mode == MODE_GUIDE) {
        if (key == K_A || key == K_B) {
            a->mode = MODE_MAIN;
        }
        return;
    }
    int rows = kb_char_rows(a->kb_mode);
    switch (key) {
    case K_UP:
        if (a->kb_row == rows) {
            a->kb_row = rows - 1;
            if (a->kb_col > 9) {
                a->kb_col = 9;
            }
        } else if (a->kb_row > 0) {
            a->kb_row--;
        }
        break;
    case K_DOWN:
        if (a->kb_row == rows - 1) {
            a->kb_row = rows;
            if (a->kb_col > 3) {
                a->kb_col = 3;
            }
        } else if (a->kb_row < rows - 1) {
            a->kb_row++;
        }
        break;
    case K_LEFT:
        if (a->kb_col > 0) {
            a->kb_col--;
        }
        break;
    case K_RIGHT:
        if (a->kb_row == rows ? a->kb_col < 3 : a->kb_col < 9) {
            a->kb_col++;
        }
        break;
    case K_A:
        kb_activate(a);
        break;
    case K_B:
        a->mode = MODE_MAIN;
        break;
    default:
        break;
    }
}

static int poll_key(struct App *a)
{
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
        return K_UP;
    }
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
        return K_DOWN;
    }
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
        return K_LEFT;
    }
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
        return K_RIGHT;
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE)) {
        return K_A;
    }
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressed(KEY_ESCAPE)) {
        return K_B;
    }
    unsigned p = ro_evdev_poll(&a->pad);
    if (p != 0) {
        if (p & RO_PAD_UP) {
            return K_UP;
        }
        if (p & RO_PAD_DOWN) {
            return K_DOWN;
        }
        if (p & RO_PAD_LEFT) {
            return K_LEFT;
        }
        if (p & RO_PAD_RIGHT) {
            return K_RIGHT;
        }
        int phys_a = (p & RO_PAD_EAST) != 0;
        int phys_b = (p & RO_PAD_SOUTH) != 0;
        if (a->swap_ab) {
            int tmp = phys_a;
            phys_a = phys_b;
            phys_b = tmp;
        }
        if (phys_a) {
            return K_A;
        }
        if (phys_b) {
            return K_B;
        }
    }
    return K_NONE;
}

static void add_action(struct App *a, enum ActKind kind, int wait, const char *arg)
{
    if (a->script_count >= (int)(sizeof(a->script) / sizeof(a->script[0]))) {
        return;
    }
    struct ScriptAction *act = &a->script[a->script_count++];
    act->kind = kind;
    act->wait = wait;
    snprintf(act->arg, sizeof(act->arg), "%s", arg != NULL ? arg : "");
}

static void parse_script(struct App *a, const char *text)
{
    char copy[1024];
    snprintf(copy, sizeof(copy), "%s", text);
    char *save = NULL;
    for (char *token = strtok_r(copy, ",;\n", &save); token != NULL;
         token = strtok_r(NULL, ",;\n", &save)) {
        while (*token == ' ' || *token == '\t') {
            token++;
        }
        for (size_t i = strlen(token); i > 0 && (token[i - 1] == ' ' || token[i - 1] == '\t'); i--) {
            token[i - 1] = '\0';
        }
        if (*token == '\0') {
            continue;
        }
        if (strncmp(token, "wait:", 5) == 0) {
            add_action(a, ACT_WAIT, atoi(token + 5), NULL);
        } else if (strncmp(token, "shot:", 5) == 0) {
            add_action(a, ACT_SHOT, 0, token + 5);
        } else if (strcmp(token, "up") == 0) {
            add_action(a, ACT_UP, 0, NULL);
        } else if (strcmp(token, "down") == 0) {
            add_action(a, ACT_DOWN, 0, NULL);
        } else if (strcmp(token, "left") == 0) {
            add_action(a, ACT_LEFT, 0, NULL);
        } else if (strcmp(token, "right") == 0) {
            add_action(a, ACT_RIGHT, 0, NULL);
        } else if (strcmp(token, "a") == 0) {
            add_action(a, ACT_A, 0, NULL);
        } else if (strcmp(token, "b") == 0) {
            add_action(a, ACT_B, 0, NULL);
        } else if (strcmp(token, "quit") == 0) {
            add_action(a, ACT_QUIT, 0, NULL);
        } else {
            fprintf(stderr, "remote-ops-settings: ignoring script token '%s'\n", token);
        }
    }
}

static int script_key(struct App *a)
{
    if (a->script_index >= a->script_count) {
        return K_NONE;
    }
    if (a->script_wait > 0) {
        a->script_wait--;
        return K_NONE;
    }
    struct ScriptAction *act = &a->script[a->script_index++];
    switch (act->kind) {
    case ACT_WAIT:
        a->script_wait = act->wait;
        return K_NONE;
    case ACT_UP:
        return K_UP;
    case ACT_DOWN:
        return K_DOWN;
    case ACT_LEFT:
        return K_LEFT;
    case ACT_RIGHT:
        return K_RIGHT;
    case ACT_A:
        return K_A;
    case ACT_B:
        return K_B;
    case ACT_SHOT:
        a->pending_shot = 1;
        snprintf(a->shot_path, sizeof(a->shot_path), "%s", act->arg);
        return K_NONE;
    case ACT_QUIT:
    default:
        a->script_quit = 1;
        return K_NONE;
    }
}

static void add_codepoint(int *cps, int *count, int max, int cp)
{
    for (int i = 0; i < *count; i++) {
        if (cps[i] == cp) {
            return;
        }
    }
    if (*count < max) {
        cps[(*count)++] = cp;
    }
}

static void add_utf8_codepoints(int *cps, int *count, int max, const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    while (*p != 0) {
        int cp = 0;
        int extra = 0;
        if (*p < 0x80) {
            cp = *p;
        } else if ((*p & 0xE0) == 0xC0) {
            cp = *p & 0x1F;
            extra = 1;
        } else if ((*p & 0xF0) == 0xE0) {
            cp = *p & 0x0F;
            extra = 2;
        } else if ((*p & 0xF8) == 0xF0) {
            cp = *p & 0x07;
            extra = 3;
        } else {
            p++;
            continue;
        }
        p++;
        int ok = 1;
        for (int i = 0; i < extra; i++) {
            if ((*p & 0xC0) != 0x80) {
                ok = 0;
                break;
            }
            cp = (cp << 6) | (*p & 0x3F);
            p++;
        }
        if (ok) {
            add_codepoint(cps, count, max, cp);
        }
    }
}

static void load_fonts(struct App *a)
{
    int cps[2048];
    int count = 0;
    for (int c = 32; c < 127; c++) {
        add_codepoint(cps, &count, 2048, c);
    }
    add_codepoint(cps, &count, 2048, '?');
    for (int i = 0; i < S_COUNT; i++) {
        for (int lang = 0; lang < 2; lang++) {
            if (kStr[i][lang] != NULL) {
                add_utf8_codepoints(cps, &count, 2048, kStr[i][lang]);
            }
        }
    }
    const char *dir = getenv("GIZLET_FONT_DIR");
    if (dir == NULL || *dir == '\0') {
        dir = "/data/device/runtime/1/share/fonts";
    }
    char regular[512];
    char bold[512];
    snprintf(regular, sizeof(regular), "%s/GizletSans-Regular.ttf", dir);
    snprintf(bold, sizeof(bold), "%s/GizletSans-Bold.ttf", dir);
    if (FileExists(regular)) {
        a->font_body = LoadFontEx(regular, 20, cps, count);
        a->font_title = LoadFontEx(FileExists(bold) ? bold : regular, 28, cps, count);
        a->have_font = 1;
    } else {
        a->font_body = GetFontDefault();
        a->font_title = GetFontDefault();
        a->have_font = 0;
        a->zh = 0;
    }
}

static void draw_text_c(Font font, const char *text, float x, float y, float size, float spacing, Color color)
{
    DrawTextEx(font, text, (Vector2){x, y}, size, spacing, color);
}

static float text_width(Font font, const char *text, float size, float spacing)
{
    return MeasureTextEx(font, text, size, spacing).x;
}

static void draw_text_centered(Font font, const char *text, float cx, float y, float size, float spacing, Color color)
{
    float w = text_width(font, text, size, spacing);
    draw_text_c(font, text, cx - w * 0.5f, y, size, spacing, color);
}

static void draw_text_right(Font font, const char *text, float right, float y, float size, float spacing, Color color)
{
    float w = text_width(font, text, size, spacing);
    draw_text_c(font, text, right - w, y, size, spacing, color);
}

static void draw_main(struct App *a, float s)
{
    int W = GetScreenWidth();
    int H = GetScreenHeight();
    const Color bg = {13, 17, 23, 255};
    const Color panel = {22, 27, 34, 255};
    const Color border = {48, 54, 61, 255};
    const Color text = {230, 237, 243, 255};
    const Color dim = {139, 148, 158, 255};
    const Color accent = {31, 111, 235, 255};
    const Color green = {63, 185, 80, 255};
    const Color red = {248, 81, 73, 255};
    const Color white = {255, 255, 255, 255};

    float margin = 24.0f * s;
    float body = 20.0f * s;
    float title = 28.0f * s;
    float small = 15.0f * s;

    ClearBackground(bg);
    draw_text_c(a->font_title, tr(a->zh, S_TITLE), margin, 18.0f * s, title, 1.0f, text);
    char subtitle[128];
    snprintf(subtitle, sizeof(subtitle), "%s  v%s", tr(a->zh, S_SUBTITLE), RO_VERSION);
    draw_text_right(a->font_body, subtitle, (float)W - margin, 26.0f * s, small, 0.5f, dim);

    float panel_y = 64.0f * s;
    float panel_h = 60.0f * s;
    Rectangle status_rec = {margin, panel_y, (float)W - 2.0f * margin, panel_h};
    DrawRectangleRounded(status_rec, 0.18f, 8, panel);
    DrawRectangleRoundedLinesEx(status_rec, 0.18f, 8, 1.0f, border);
    draw_text_c(a->font_body, tr(a->zh, S_STATUS), margin + 14.0f * s, panel_y + 8.0f * s, small, 0.5f, dim);
    Color state_color = a->running ? green : dim;
    DrawCircle((int)(margin + 20.0f * s), (int)(panel_y + 37.0f * s), 5.0f * s, state_color);
    const char *state_text = a->running ? tr(a->zh, S_RUNNING) : tr(a->zh, S_STOPPED);
    draw_text_c(a->font_body, state_text, margin + 32.0f * s, panel_y + 23.0f * s, body, 0.5f, state_color);
    if (a->running && a->pid > 0) {
        char pid_text[32];
        snprintf(pid_text, sizeof(pid_text), "PID %d", a->pid);
        draw_text_right(a->font_body, pid_text, (float)W - margin - 14.0f * s, panel_y + 28.0f * s, small, 0.5f, dim);
    }
    int port = ro_config_get_port(&a->cfg);
    char listen_text[64];
    snprintf(listen_text, sizeof(listen_text), "0.0.0.0:%d", port > 0 ? port : RO_DEFAULT_PORT);
    draw_text_right(a->font_body, listen_text, (float)W - margin - 14.0f * s, panel_y + 8.0f * s, small, 0.5f, dim);

    const char *labels[6];
    char port_value[16];
    snprintf(port_value, sizeof(port_value), "%d", port > 0 ? port : RO_DEFAULT_PORT);
    const char *values[6] = {NULL, NULL, port_value, a->cfg.psk[0] != '\0' ? tr(a->zh, S_PSK_CUSTOM) : tr(a->zh, S_PSK_DEFAULT), NULL, NULL};
    labels[0] = a->running ? tr(a->zh, S_STOP) : tr(a->zh, S_START);
    labels[1] = tr(a->zh, S_RESTART);
    labels[2] = tr(a->zh, S_PORT);
    labels[3] = tr(a->zh, S_PSK);
    labels[4] = tr(a->zh, S_GUIDE);
    labels[5] = tr(a->zh, S_EXIT);

    float row_y = panel_y + panel_h + 10.0f * s;
    float row_h = 38.0f * s;
    float row_gap = 4.0f * s;
    for (int i = 0; i < 6; i++) {
        Rectangle rec = {margin, row_y, (float)W - 2.0f * margin, row_h};
        int selected = a->focus == i;
        DrawRectangleRounded(rec, 0.2f, 8, selected ? accent : panel);
        if (!selected) {
            DrawRectangleRoundedLinesEx(rec, 0.2f, 8, 1.0f, border);
        }
        Color label_color = selected ? white : text;
        draw_text_c(a->font_body, labels[i], margin + 16.0f * s, row_y + 9.0f * s, body, 0.5f, label_color);
        if (values[i] != NULL) {
            draw_text_right(a->font_body, values[i], (float)W - margin - 16.0f * s, row_y + 10.0f * s, small + 1.0f * s, 0.5f,
                            selected ? white : dim);
        }
        row_y += row_h + row_gap;
    }

    if (a->toast_frames > 0 && a->toast[0] != '\0') {
        Color tc = a->toast_kind == TOAST_ERR ? red : green;
        draw_text_centered(a->font_body, a->toast, (float)W * 0.5f, (float)H - 56.0f * s, small + 1.0f * s, 0.5f, tc);
    }
    draw_text_centered(a->font_body, tr(a->zh, S_HINT_MAIN), (float)W * 0.5f, (float)H - 28.0f * s, small, 0.5f, dim);
}

static void draw_guide(struct App *a, float s)
{
    int W = GetScreenWidth();
    int H = GetScreenHeight();
    const Color bg = {13, 17, 23, 255};
    const Color panel = {22, 27, 34, 255};
    const Color border = {48, 54, 61, 255};
    const Color text = {230, 237, 243, 255};
    const Color dim = {139, 148, 158, 255};
    const Color link = {88, 166, 255, 255};
    float margin = 24.0f * s;
    float small = 15.0f * s;
    float body = 18.0f * s;
    ClearBackground(bg);
    draw_text_c(a->font_title, tr(a->zh, S_GUIDE), margin, 18.0f * s, 26.0f * s, 1.0f, text);
    char version[32];
    snprintf(version, sizeof(version), "v%s", RO_VERSION);
    draw_text_right(a->font_body, version, (float)W - margin, 26.0f * s, small, 0.5f, dim);

    Rectangle content = {margin, 64.0f * s, (float)W - 2.0f * margin, 344.0f * s};
    DrawRectangleRounded(content, 0.05f, 8, panel);
    DrawRectangleRoundedLinesEx(content, 0.05f, 8, 1.0f, border);

    float x = margin + 16.0f * s;
    float y = 78.0f * s;
    float line_h = 24.0f * s;
    draw_text_c(a->font_title, tr(a->zh, S_GUIDE_TITLE), x, y, 22.0f * s, 0.5f, text);
    y += 40.0f * s;
    draw_text_c(a->font_body, tr(a->zh, S_GUIDE_STEP1), x, y, body, 0.4f, text);
    y += line_h + 4.0f * s;

    const char *url = tr(a->zh, S_GUIDE_URL);
    float url_w = text_width(a->font_body, url, body, 0.4f);
    Rectangle url_rec = {x - 6.0f * s, y - 4.0f * s, url_w + 12.0f * s, 26.0f * s};
    DrawRectangleRounded(url_rec, 0.2f, 6, bg);
    DrawRectangleRoundedLinesEx(url_rec, 0.2f, 6, 1.0f, border);
    draw_text_c(a->font_body, url, x, y, body, 0.4f, link);
    y += line_h + 14.0f * s;

    draw_text_c(a->font_body, tr(a->zh, S_GUIDE_STEP2), x, y, body, 0.4f, text);
    y += line_h;
    char command[128];
    int port = ro_config_get_port(&a->cfg);
    if (port <= 0) {
        port = RO_DEFAULT_PORT;
    }
    snprintf(command, sizeof(command), "remote-ops-proxy --remote <device-ip>:%d", port);
    draw_text_c(a->font_body, command, x + 12.0f * s, y, body - 1.0f * s, 0.4f, link);
    y += line_h - 2.0f * s;
    draw_text_c(a->font_body, tr(a->zh, S_GUIDE_IP_HINT), x + 12.0f * s, y, small - 1.0f * s, 0.4f, dim);
    y += line_h + 10.0f * s;

    draw_text_c(a->font_body, tr(a->zh, S_GUIDE_STEP3), x, y, body, 0.4f, text);
    y += line_h + 4.0f * s;
    draw_text_c(a->font_body, tr(a->zh, S_GUIDE_STEP4), x, y, body, 0.4f, text);

    draw_text_centered(a->font_body, tr(a->zh, S_HINT_GUIDE), (float)W * 0.5f, (float)H - 28.0f * s, small, 0.5f, dim);
}

static void draw_keyboard(struct App *a, float s)
{
    int W = GetScreenWidth();
    int H = GetScreenHeight();
    const Color bg = {13, 17, 23, 255};
    const Color panel = {22, 27, 34, 255};
    const Color border = {48, 54, 61, 255};
    const Color text = {230, 237, 243, 255};
    const Color dim = {139, 148, 158, 255};
    const Color accent = {31, 111, 235, 255};
    const Color white = {255, 255, 255, 255};

    float margin = 20.0f * s;
    float title_size = 24.0f * s;
    float body = 20.0f * s;
    float small = 15.0f * s;
    float grid_w = (float)W - 2.0f * margin;
    float gap = 4.0f * s;

    ClearBackground(bg);
    draw_text_c(a->font_title, tr(a->zh, a->kb_mode == KB_PORT ? S_EDIT_PORT : S_EDIT_PSK), margin, 14.0f * s,
                title_size, 1.0f, text);

    Rectangle input_rec = {margin, 48.0f * s, grid_w, 42.0f * s};
    DrawRectangleRounded(input_rec, 0.18f, 8, panel);
    DrawRectangleRoundedLinesEx(input_rec, 0.18f, 8, 1.5f, accent);
    char shown[RO_PSK_MAX + 8];
    snprintf(shown, sizeof(shown), "%s_", a->buf);
    draw_text_c(a->font_body, shown, margin + 12.0f * s, 56.0f * s, body, 0.5f, text);

    const char *hint = tr(a->zh, a->kb_mode == KB_PORT ? S_PORT_HINT : S_PSK_HINT);
    draw_text_c(a->font_body, hint, margin, 96.0f * s, small, 0.5f, dim);

    int rows = kb_char_rows(a->kb_mode);
    float cell_h = 40.0f * s;
    float cell_w = (grid_w - gap * 9.0f) / 10.0f;
    float y = 122.0f * s;
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < 10; c++) {
            Rectangle rec = {margin + (float)c * (cell_w + gap), y, cell_w, cell_h};
            int selected = a->kb_row == r && a->kb_col == c;
            DrawRectangleRounded(rec, 0.2f, 6, selected ? accent : panel);
            if (!selected) {
                DrawRectangleRoundedLinesEx(rec, 0.2f, 6, 1.0f, border);
            }
            char ch[2] = {kb_cell(a->kb_mode, r, c)[0], '\0'};
            float tw = text_width(a->font_body, ch, body, 0.5f);
            draw_text_c(a->font_body, ch, rec.x + (cell_w - tw) * 0.5f, y + (cell_h - body) * 0.5f - 1.0f * s,
                        body, 0.5f, selected ? white : text);
        }
        y += cell_h + gap;
    }

    y += 6.0f * s;
    const enum StrId func_ids[4] = {S_DEL, S_CLEAR, S_CANCEL, S_OK};
    float func_w = (grid_w - gap * 3.0f) / 4.0f;
    for (int c = 0; c < 4; c++) {
        Rectangle rec = {margin + (float)c * (func_w + gap), y, func_w, cell_h + 2.0f * s};
        int selected = a->kb_row == rows && a->kb_col == c;
        DrawRectangleRounded(rec, 0.2f, 6, selected ? accent : panel);
        if (!selected) {
            DrawRectangleRoundedLinesEx(rec, 0.2f, 6, 1.0f, border);
        }
        float tw = text_width(a->font_body, tr(a->zh, func_ids[c]), small + 2.0f * s, 0.5f);
        draw_text_c(a->font_body, tr(a->zh, func_ids[c]), rec.x + (func_w - tw) * 0.5f,
                    y + (cell_h - small) * 0.5f, small + 2.0f * s, 0.5f, selected ? white : text);
    }

    if (a->toast_frames > 0 && a->toast[0] != '\0') {
        Color tc = a->toast_kind == TOAST_ERR ? (Color){248, 81, 73, 255} : (Color){63, 185, 80, 255};
        draw_text_centered(a->font_body, a->toast, (float)W * 0.5f, (float)H - 54.0f * s, small + 1.0f * s, 0.5f, tc);
    }
    draw_text_centered(a->font_body, tr(a->zh, S_HINT_EDIT), (float)W * 0.5f, (float)H - 26.0f * s, small, 0.5f, dim);
}

/* raylib's TakeScreenshot resolves names against the read-only package
 * folder, so grab the frame and export it to the exact path instead. */
static void take_screenshot(const char *path)
{
    Image image = LoadImageFromScreen();
    if (image.data == NULL) {
        fprintf(stderr, "remote-ops-settings: cannot capture the screen\n");
        return;
    }
    if (!ExportImage(image, path)) {
        fprintf(stderr, "remote-ops-settings: cannot save %s\n", path);
    }
    UnloadImage(image);
}

static int valid_service_id(const char *s)
{
    if (s == NULL || *s == '\0') {
        return 0;
    }
    for (const char *p = s; *p != '\0'; p++) {
        if (!(isalnum((unsigned char)*p) || *p == '.' || *p == '-' || *p == '_')) {
            return 0;
        }
    }
    return 1;
}

int main(int argc, char **argv)
{
    struct App app;
    memset(&app, 0, sizeof(app));

    const char *state_override = NULL;
    const char *lang_override = NULL;
    const char *swap_override = NULL;
    const char *script_arg = NULL;
    const char *screenshot_arg = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--self-test") == 0) {
            app.self_test = 1;
        } else if (strcmp(argv[i], "--script") == 0 && i + 1 < argc) {
            script_arg = argv[++i];
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshot_arg = argv[++i];
        } else if (strcmp(argv[i], "--state-dir") == 0 && i + 1 < argc) {
            state_override = argv[++i];
        } else if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) {
            lang_override = argv[++i];
        } else if (strcmp(argv[i], "--swap-ab") == 0 && i + 1 < argc) {
            swap_override = argv[++i];
        }
    }

    const char *lang = lang_override != NULL ? lang_override : getenv("GIZLET_LANG");
    app.zh = lang != NULL && (lang[0] == 'z' || lang[0] == 'Z') && (lang[1] == 'h' || lang[1] == 'H');
    const char *swap = swap_override != NULL ? swap_override : getenv("GIZLET_SWAP_AB");
    app.swap_ab = swap != NULL && strcmp(swap, "1") == 0;

    const char *service_id = getenv("GIZLET_SERVICE_ID");
    if (!valid_service_id(service_id)) {
        service_id = DEFAULT_SERVICE_ID;
    }
    snprintf(app.service_id, sizeof(app.service_id), "%s", service_id);

    const char *state_dir = state_override;
    if (state_dir == NULL || *state_dir == '\0') {
        state_dir = getenv("GIZLET_STATE_DIR");
    }
    if (state_dir == NULL || *state_dir == '\0') {
        state_dir = getenv("HOME");
    }
    if (state_dir == NULL || *state_dir == '\0') {
        state_dir = ".";
    }
    if (snprintf(app.config_path, sizeof(app.config_path), "%s/config", state_dir) >= (int)sizeof(app.config_path)) {
        fprintf(stderr, "remote-ops-settings: state path is too long\n");
        return 1;
    }
    char err[256];
    if (ro_config_load_file(app.config_path, &app.cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "remote-ops-settings: %s; using defaults\n", err);
        ro_config_defaults(&app.cfg);
        set_toast(&app, err, TOAST_ERR);
    }

    if (script_arg == NULL) {
        script_arg = getenv("REMOTE_OPS_SETTINGS_SCRIPT");
    }
    if (screenshot_arg != NULL && script_arg == NULL) {
        char buf[640];
        snprintf(buf, sizeof(buf), "wait:8,shot:%s,quit", screenshot_arg);
        parse_script(&app, buf);
    } else if (script_arg != NULL) {
        parse_script(&app, script_arg);
    } else {
        /* One-shot test hook for launches from the launcher (gizlet start). */
        char script_path[640];
        snprintf(script_path, sizeof(script_path), "%s", app.config_path);
        char *slash = strrchr(script_path, '/');
        if (slash != NULL) {
            *slash = '\0';
            size_t len = strlen(script_path);
            snprintf(script_path + len, sizeof(script_path) - len, "/settings-test-script");
            FILE *f = fopen(script_path, "r");
            if (f != NULL) {
                char buf[1024];
                size_t n = fread(buf, 1, sizeof(buf) - 1, f);
                fclose(f);
                buf[n] = '\0';
                unlink(script_path);
                parse_script(&app, buf);
                app.script_file_used = app.script_count > 0;
            }
        }
    }
    if (app.self_test && app.script_count == 0) {
        parse_script(&app, "wait:6,quit");
    }

    SetTraceLogLevel(LOG_WARNING);
    InitWindow(0, 0, "RemoteOps Agent");
    if (!IsWindowReady()) {
        fprintf(stderr, "remote-ops-settings: cannot open a window\n");
        return 1;
    }
    SetExitKey(KEY_NULL);
    SetTargetFPS(30);
    HideCursor();
    load_fonts(&app);
    ro_evdev_open(&app.pad);
    refresh_status(&app);

    bool quit = false;
    while (!quit && !WindowShouldClose()) {
        int key = poll_key(&app);
        int skey = script_key(&app);
        if (skey != K_NONE) {
            key = skey;
        }
        if (key != K_NONE) {
            handle_key(&app, key);
        }
        if (app.frames % 60 == 0) {
            refresh_status(&app);
        }
        if (app.toast_frames > 0) {
            app.toast_frames--;
        }
        if (app.pad.count == 0 && app.frames % 120 == 0) {
            ro_evdev_rescan(&app.pad);
        }

        float s = (float)GetScreenHeight() / 480.0f;
        if (s < 0.75f) {
            s = 0.75f;
        }
        if (s > 3.0f) {
            s = 3.0f;
        }
        BeginDrawing();
        if (app.mode == MODE_MAIN) {
            draw_main(&app, s);
        } else if (app.mode == MODE_GUIDE) {
            draw_guide(&app, s);
        } else {
            draw_keyboard(&app, s);
        }
        EndDrawing();
        if (app.pending_shot) {
            take_screenshot(app.shot_path);
            app.pending_shot = 0;
        }
        if (app.script_quit || app.exit_requested) {
            quit = true;
        }
        app.frames++;
    }

    if (app.self_test) {
        printf("remote-ops-settings: self-test ok (running=%d pid=%d font=%d port=%d zh=%d)\n",
               app.running, app.pid, app.have_font, ro_config_get_port(&app.cfg), app.zh);
    }
    if (app.script_file_used) {
        fprintf(stderr, "remote-ops-settings: script finished (frames=%d mode=%d running=%d font=%d zh=%d)\n",
                app.frames, (int)app.mode, app.running, app.have_font, app.zh);
        fflush(stderr);
    }
    ro_evdev_close(&app.pad);
    /* Skip CloseWindow: runtime 1's raylib 6.0 dies with SIGBUS in its DRM
     * teardown here; exiting releases the DRM master and all descriptors. */
    return 0;
}
