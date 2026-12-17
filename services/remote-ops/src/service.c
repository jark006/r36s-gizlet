#define _GNU_SOURCE
/* Entry point of the RemoteOps Agent Gizlet service.
 *
 * Reads $GIZLET_STATE_DIR/config and replaces itself with the bundled
 * remote-ops-agent binary, so systemd signals and restarts reach the agent
 * directly. */
#include "config.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int package_dir(char *out, size_t outlen)
{
    char exe[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (n < 0) {
        perror("remote-ops-service: readlink /proc/self/exe");
        return -1;
    }
    exe[n] = '\0';
    /* .../bin/remote-ops-service -> ... */
    char *slash = strrchr(exe, '/');
    if (slash == NULL) {
        return -1;
    }
    *slash = '\0';
    slash = strrchr(exe, '/');
    if (slash == NULL) {
        return -1;
    }
    *slash = '\0';
    if (snprintf(out, outlen, "%s", exe) >= (int)outlen) {
        return -1;
    }
    return 0;
}

int main(void)
{
    char root[PATH_MAX];
    if (package_dir(root, sizeof(root)) != 0) {
        fprintf(stderr, "remote-ops-service: cannot locate package directory\n");
        return 1;
    }

    const char *state = getenv("GIZLET_STATE_DIR");
    if (state == NULL || *state == '\0') {
        state = ".";
    }
    char config_path[PATH_MAX];
    if (snprintf(config_path, sizeof(config_path), "%s/config", state) >= (int)sizeof(config_path)) {
        fprintf(stderr, "remote-ops-service: state path is too long\n");
        return 1;
    }

    struct ro_config cfg;
    char err[256];
    if (ro_config_load_file(config_path, &cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "remote-ops-service: %s; using defaults\n", err);
        ro_config_defaults(&cfg);
    }

    char agent[PATH_MAX];
    if (snprintf(agent, sizeof(agent), "%s/bin/remote-ops-agent", root) >= (int)sizeof(agent)) {
        fprintf(stderr, "remote-ops-service: package path is too long\n");
        return 1;
    }

    const char *argv[6];
    int argc = 0;
    argv[argc++] = "remote-ops-agent";
    argv[argc++] = "--listen";
    argv[argc++] = cfg.listen;
    if (cfg.psk[0] != '\0') {
        argv[argc++] = "--psk";
        argv[argc++] = cfg.psk;
    }
    argv[argc] = NULL;

    fprintf(stderr, "remote-ops-service: starting agent on %s (custom PSK: %s)\n",
            cfg.listen, cfg.psk[0] != '\0' ? "yes" : "no");
    execv(agent, (char *const *)argv);
    fprintf(stderr, "remote-ops-service: cannot execute %s: %s\n", agent, strerror(errno));
    return 1;
}
