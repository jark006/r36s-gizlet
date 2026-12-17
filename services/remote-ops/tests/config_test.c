#include "config.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures = 0;

#define CHECK(cond)                                                               \
    do {                                                                          \
        if (!(cond)) {                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
            failures++;                                                           \
        }                                                                         \
    } while (0)

int main(void)
{
    struct ro_config cfg;
    char err[256];

    ro_config_defaults(&cfg);
    CHECK(strcmp(cfg.listen, RO_DEFAULT_LISTEN) == 0);
    CHECK(cfg.psk[0] == '\0');
    CHECK(ro_config_get_port(&cfg) == RO_DEFAULT_PORT);
    CHECK(ro_config_validate(&cfg, err, sizeof(err)) == 0);

    CHECK(ro_config_parse("listen=127.0.0.1:9000\npsk=secret key\n", &cfg, err, sizeof(err)) == 0);
    CHECK(strcmp(cfg.listen, "127.0.0.1:9000") == 0);
    CHECK(strcmp(cfg.psk, "secret key") == 0);
    CHECK(ro_config_get_port(&cfg) == 9000);

    CHECK(ro_config_parse("# comment\n\nlisten=0.0.0.0:1024\r\n", &cfg, err, sizeof(err)) == 0);
    CHECK(strcmp(cfg.listen, "0.0.0.0:1024") == 0);
    CHECK(cfg.psk[0] == '\0');

    CHECK(ro_config_parse("listen=0.0.0.0:80\n", &cfg, err, sizeof(err)) != 0);
    CHECK(ro_config_parse("listen=999.0.0.1:8022\n", &cfg, err, sizeof(err)) != 0);
    CHECK(ro_config_parse("listen=0.0.0.0\n", &cfg, err, sizeof(err)) != 0);
    CHECK(ro_config_parse("unknown=1\n", &cfg, err, sizeof(err)) != 0);
    CHECK(ro_config_parse("listen=0.0.0.0:65536\n", &cfg, err, sizeof(err)) != 0);

    CHECK(ro_config_parse("listen=0.0.0.0:8022\n", &cfg, err, sizeof(err)) == 0);
    CHECK(!ro_config_valid_port(1023));
    CHECK(ro_config_valid_port(1024));
    CHECK(ro_config_valid_port(65535));
    CHECK(!ro_config_valid_port(65536));

    CHECK(ro_config_parse("listen=127.0.0.1:8022\n", &cfg, err, sizeof(err)) == 0);
    ro_config_set_port(&cfg, 9999);
    CHECK(strcmp(cfg.listen, "127.0.0.1:9999") == 0);
    CHECK(ro_config_get_port(&cfg) == 9999);

    snprintf(cfg.psk, sizeof(cfg.psk), "bad\nkey");
    CHECK(ro_config_validate(&cfg, err, sizeof(err)) != 0);
    cfg.psk[3] = ' ';
    CHECK(ro_config_validate(&cfg, err, sizeof(err)) == 0);

    const char *path = "/tmp/remote-ops-config-test";
    unlink(path);
    ro_config_load_file(path, &cfg, err, sizeof(err));
    CHECK(strcmp(cfg.listen, RO_DEFAULT_LISTEN) == 0 && cfg.psk[0] == '\0');

    ro_config_defaults(&cfg);
    ro_config_set_port(&cfg, 18022);
    snprintf(cfg.psk, sizeof(cfg.psk), "abcXYZ-123");
    CHECK(ro_config_save_file(path, &cfg, err, sizeof(err)) == 0);
    struct stat st;
    CHECK(stat(path, &st) == 0);
    CHECK((st.st_mode & 0777) == 0600);

    struct ro_config loaded;
    CHECK(ro_config_load_file(path, &loaded, err, sizeof(err)) == 0);
    CHECK(strcmp(loaded.listen, "0.0.0.0:18022") == 0);
    CHECK(strcmp(loaded.psk, "abcXYZ-123") == 0);
    unlink(path);

    if (failures != 0) {
        fprintf(stderr, "%d configuration test(s) failed\n", failures);
        return 1;
    }
    printf("config tests ok\n");
    return 0;
}
