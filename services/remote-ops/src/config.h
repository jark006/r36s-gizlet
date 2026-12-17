#ifndef REMOTE_OPS_CONFIG_H
#define REMOTE_OPS_CONFIG_H

#include <stddef.h>

#define RO_DEFAULT_LISTEN "0.0.0.0:8022"
#define RO_DEFAULT_PORT 8022
#define RO_MIN_PORT 1024
#define RO_MAX_PORT 65535
#define RO_LISTEN_MAX 64
#define RO_PSK_MAX 256

struct ro_config {
    char listen[RO_LISTEN_MAX];
    char psk[RO_PSK_MAX];
};

void ro_config_defaults(struct ro_config *cfg);
int ro_config_valid_port(int port);
int ro_config_validate(const struct ro_config *cfg, char *err, size_t errlen);
int ro_config_parse(const char *text, struct ro_config *cfg, char *err, size_t errlen);
/* Returns 0 when the file is missing (defaults are used), -1 on error. */
int ro_config_load_file(const char *path, struct ro_config *cfg, char *err, size_t errlen);
int ro_config_save_file(const char *path, const struct ro_config *cfg, char *err, size_t errlen);
void ro_config_set_port(struct ro_config *cfg, int port);
int ro_config_get_port(const struct ro_config *cfg);

#endif
