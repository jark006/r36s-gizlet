#define _POSIX_C_SOURCE 200809L
#include "config.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void set_error(char *err, size_t errlen, const char *message)
{
    if (err != NULL && errlen > 0) {
        snprintf(err, errlen, "%s", message);
    }
}

static const char *skip_space(const char *s)
{
    while (*s == ' ' || *s == '\t') {
        s++;
    }
    return s;
}

static size_t trim_right(char *s)
{
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
    return len;
}

static int valid_ipv4(const char *s)
{
    int octets = 0;
    const char *p = s;
    while (*p != '\0') {
        if (octets >= 4) {
            return 0;
        }
        int value = 0;
        int digits = 0;
        while (*p >= '0' && *p <= '9') {
            value = value * 10 + (*p - '0');
            if (value > 255 || ++digits > 3) {
                return 0;
            }
            p++;
        }
        if (digits == 0) {
            return 0;
        }
        octets++;
        if (*p == '.') {
            p++;
            if (*p == '\0') {
                return 0;
            }
        } else if (*p != '\0') {
            return 0;
        }
    }
    return octets == 4;
}

/* Splits "A.B.C.D:PORT". Returns 0 on success, -1 when malformed. */
static int parse_listen(const char *listen, int *port_out)
{
    char host[RO_LISTEN_MAX];
    const char *colon = strrchr(listen, ':');
    if (colon == NULL) {
        return -1;
    }
    size_t host_len = (size_t)(colon - listen);
    if (host_len == 0 || host_len >= sizeof(host)) {
        return -1;
    }
    memcpy(host, listen, host_len);
    host[host_len] = '\0';
    if (!valid_ipv4(host)) {
        return -1;
    }
    const char *digits = colon + 1;
    if (*digits == '\0' || strlen(digits) > 5) {
        return -1;
    }
    int port = 0;
    for (const char *p = digits; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') {
            return -1;
        }
        port = port * 10 + (*p - '0');
    }
    if (!ro_config_valid_port(port)) {
        return -1;
    }
    if (port_out != NULL) {
        *port_out = port;
    }
    return 0;
}

static int valid_psk(const char *psk)
{
    size_t len = strlen(psk);
    if (len >= RO_PSK_MAX) {
        return 0;
    }
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)psk[i];
        if (c < 0x20 || c == 0x7f) {
            return 0;
        }
    }
    return 1;
}

void ro_config_defaults(struct ro_config *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    snprintf(cfg->listen, sizeof(cfg->listen), "%s", RO_DEFAULT_LISTEN);
}

int ro_config_valid_port(int port)
{
    return port >= RO_MIN_PORT && port <= RO_MAX_PORT;
}

int ro_config_validate(const struct ro_config *cfg, char *err, size_t errlen)
{
    if (parse_listen(cfg->listen, NULL) != 0) {
        set_error(err, errlen, "invalid listen address: expected IPv4:port with port 1024-65535");
        return -1;
    }
    if (!valid_psk(cfg->psk)) {
        set_error(err, errlen, "invalid PSK: must be under 256 printable bytes");
        return -1;
    }
    return 0;
}

int ro_config_parse(const char *text, struct ro_config *cfg, char *err, size_t errlen)
{
    struct ro_config parsed;
    ro_config_defaults(&parsed);

    const char *line = text;
    while (*line != '\0') {
        const char *end = strchr(line, '\n');
        size_t raw_len = end != NULL ? (size_t)(end - line) : strlen(line);
        char buf[512];
        if (raw_len >= sizeof(buf)) {
            set_error(err, errlen, "configuration line is too long");
            return -1;
        }
        memcpy(buf, line, raw_len);
        buf[raw_len] = '\0';
        trim_right(buf);
        const char *p = skip_space(buf);
        if (*p == '\0' || *p == '#') {
            if (end == NULL) {
                break;
            }
            line = end + 1;
            continue;
        }
        const char *eq = strchr(p, '=');
        if (eq == NULL) {
            set_error(err, errlen, "configuration line has no '='");
            return -1;
        }
        char key[32];
        size_t key_len = (size_t)(eq - p);
        if (key_len == 0 || key_len >= sizeof(key)) {
            set_error(err, errlen, "invalid configuration key");
            return -1;
        }
        memcpy(key, p, key_len);
        key[key_len] = '\0';
        trim_right(key);
        const char *value = skip_space(eq + 1);
        if (strcmp(key, "listen") == 0) {
            if (strlen(value) >= sizeof(parsed.listen)) {
                set_error(err, errlen, "listen address is too long");
                return -1;
            }
            snprintf(parsed.listen, sizeof(parsed.listen), "%s", value);
        } else if (strcmp(key, "psk") == 0) {
            if (strlen(value) >= sizeof(parsed.psk)) {
                set_error(err, errlen, "PSK is too long");
                return -1;
            }
            snprintf(parsed.psk, sizeof(parsed.psk), "%s", value);
        } else {
            snprintf(err, errlen, "unknown configuration key: %s", key);
            return -1;
        }
        if (end == NULL) {
            break;
        }
        line = end + 1;
    }

    if (ro_config_validate(&parsed, err, errlen) != 0) {
        return -1;
    }
    *cfg = parsed;
    return 0;
}

int ro_config_load_file(const char *path, struct ro_config *cfg, char *err, size_t errlen)
{
    ro_config_defaults(cfg);
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        if (errno == ENOENT) {
            return 0;
        }
        snprintf(err, errlen, "cannot open %s: %s", path, strerror(errno));
        return -1;
    }
    char text[4096];
    size_t used = 0;
    while (used + 1 < sizeof(text)) {
        ssize_t n = read(fd, text + used, sizeof(text) - 1 - used);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            snprintf(err, errlen, "cannot read %s: %s", path, strerror(errno));
            close(fd);
            return -1;
        }
        if (n == 0) {
            break;
        }
        used += (size_t)n;
    }
    close(fd);
    if (used + 1 == sizeof(text)) {
        set_error(err, errlen, "configuration file is too large");
        return -1;
    }
    text[used] = '\0';
    return ro_config_parse(text, cfg, err, errlen);
}

int ro_config_save_file(const char *path, const struct ro_config *cfg, char *err, size_t errlen)
{
    if (ro_config_validate(cfg, err, errlen) != 0) {
        return -1;
    }
    char tmp[512];
    int n = snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof(tmp)) {
        set_error(err, errlen, "configuration path is too long");
        return -1;
    }
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0) {
        snprintf(err, errlen, "cannot write %s: %s", tmp, strerror(errno));
        return -1;
    }
    char text[RO_LISTEN_MAX + RO_PSK_MAX + 32];
    int len = snprintf(text, sizeof(text), "listen=%s\npsk=%s\n", cfg->listen, cfg->psk);
    size_t written = 0;
    while (written < (size_t)len) {
        ssize_t w = write(fd, text + written, (size_t)len - written);
        if (w < 0) {
            if (errno == EINTR) {
                continue;
            }
            snprintf(err, errlen, "cannot write %s: %s", tmp, strerror(errno));
            close(fd);
            unlink(tmp);
            return -1;
        }
        written += (size_t)w;
    }
    if (fsync(fd) != 0) {
        snprintf(err, errlen, "cannot sync %s: %s", tmp, strerror(errno));
        close(fd);
        unlink(tmp);
        return -1;
    }
    if (close(fd) != 0) {
        snprintf(err, errlen, "cannot close %s: %s", tmp, strerror(errno));
        unlink(tmp);
        return -1;
    }
    if (rename(tmp, path) != 0) {
        snprintf(err, errlen, "cannot replace %s: %s", path, strerror(errno));
        unlink(tmp);
        return -1;
    }
    return 0;
}

int ro_config_get_port(const struct ro_config *cfg)
{
    int port = -1;
    if (parse_listen(cfg->listen, &port) != 0) {
        return -1;
    }
    return port;
}

void ro_config_set_port(struct ro_config *cfg, int port)
{
    char port_buf[16];
    snprintf(port_buf, sizeof(port_buf), "%d", port);
    const char *colon = strrchr(cfg->listen, ':');
    if (colon != NULL) {
        size_t host_len = (size_t)(colon - cfg->listen);
        if (host_len > 0 && host_len <= 15) {
            char host[16];
            memcpy(host, cfg->listen, host_len);
            host[host_len] = '\0';
            char listen[RO_LISTEN_MAX];
            snprintf(listen, sizeof(listen), "%s:%s", host, port_buf);
            memcpy(cfg->listen, listen, sizeof(cfg->listen));
            return;
        }
    }
    snprintf(cfg->listen, sizeof(cfg->listen), "0.0.0.0:%s", port_buf);
}
