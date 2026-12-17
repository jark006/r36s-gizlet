#!/bin/sh
# scripts/root-agent.sh {start|stop|status}
#
# 在掌机上临时以 root 运行 RemoteOps Agent，仅对本次开机生效：
#   start   停用 Gizlet 管理的非 root 服务，用 systemd-run 启动 root 瞬态单元，
#           复用当前 profile 的服务配置（listen/psk）
#   stop    停止 root 瞬态单元，并恢复 start 之前正在运行的 Gizlet 服务
#   status  查看 root 瞬态单元与 Gizlet 服务状态
#
# 需在掌机上以 root 执行，例如：
#   ssh root@192.168.43.201 'sh -s -- start' < scripts/root-agent.sh
# 重启后瞬态单元消失，Gizlet 服务按其开机设置恢复非 root 运行。
set -eu

service_id=io.github.jark006.remote-ops
gizlet_unit=gizlet-service-$service_id.service
root_unit=remote-ops-root
service_dir=${SERVICE_DIR:-/data/device/packages/services/$service_id}
state_dir=${STATE_DIR:-/run/gizlet/profile/services/$service_id}
service_bin=$service_dir/bin/remote-ops-service
marker=/run/remote-ops-root-agent.stopped-gizlet

die()
{
    printf 'root-agent: %s\n' "$*" >&2
    exit 1
}

usage()
{
    printf 'usage: %s {start|stop|status}\n' "$0" >&2
    exit 2
}

require_root()
{
    [ "$(id -u)" -eq 0 ] || die 'must run as root on the handheld'
}

gizlet_unit_exists()
{
    [ -f "/run/systemd/system/$gizlet_unit" ]
}

agent_listening()
{
    pid=$1
    ss -lntp 2>/dev/null | grep -q "pid=$pid,"
}

show_root_pid()
{
    pid=$(systemctl show -P MainPID "$root_unit" 2>/dev/null || true)
    printf '%s\n' "${pid:-0}"
}

show_status()
{
    if systemctl is-active --quiet "$root_unit" 2>/dev/null; then
        pid=$(show_root_pid)
        printf 'root agent: active (unit %s, pid %s)\n' "$root_unit" "$pid"
        if [ "$pid" != 0 ]; then
            ps -o pid=,user=,args= -p "$pid" 2>/dev/null || true
        fi
    else
        printf 'root agent: inactive\n'
    fi

    if systemctl is-active --quiet "$gizlet_unit" 2>/dev/null; then
        printf 'gizlet service: active (%s)\n' "$gizlet_unit"
    else
        printf 'gizlet service: inactive (%s)\n' "$gizlet_unit"
    fi

    # ss 显示的进程名来自 comm，受 15 字节限制为 remote-ops-agen。
    listeners=$(ss -lntp 2>/dev/null | grep 'remote-ops' || true)
    if [ -n "$listeners" ]; then
        printf '%s\n' "$listeners"
    fi
}

restore_gizlet()
{
    if gizlet_unit_exists; then
        if systemctl start "$gizlet_unit" 2>/dev/null; then
            printf 'restarted gizlet service %s\n' "$gizlet_unit"
        else
            printf 'root-agent: failed to restart %s\n' "$gizlet_unit" >&2
            exit 1
        fi
    else
        printf 'root-agent: %s is not registered; run: gizlet service start %s\n' \
            "$gizlet_unit" "$service_id" >&2
    fi
}

start()
{
    [ -x "$service_bin" ] || die "missing $service_bin; install the Gizlet service first"

    if systemctl is-active --quiet "$root_unit" 2>/dev/null; then
        printf 'root agent already active\n'
        show_status
        return 0
    fi

    if systemctl is-active --quiet "$gizlet_unit" 2>/dev/null; then
        systemctl stop "$gizlet_unit"
        : > "$marker"
        printf 'stopped gizlet service %s\n' "$gizlet_unit"
    else
        rm -f "$marker"
    fi

    systemctl reset-failed "$root_unit" 2>/dev/null || true
    systemd-run --quiet --unit="$root_unit" --collect \
        --description='Temporary root RemoteOps agent' \
        --service-type=exec \
        --property=Restart=on-failure \
        --property=RestartSec=2 \
        --property=TimeoutStopSec=15 \
        --property=KillMode=control-group \
        --property=StandardInput=null \
        --property=StandardOutput=journal \
        --property=StandardError=journal \
        --setenv=GIZLET_STATE_DIR="$state_dir" \
        --setenv=GIZLET_PREFIX=/data \
        --setenv=PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
        --setenv=HOME=/root \
        "$service_bin"

    i=0
    while [ "$i" -lt 10 ]; do
        if systemctl is-active --quiet "$root_unit" 2>/dev/null; then
            pid=$(show_root_pid)
            if [ "$pid" != 0 ] && agent_listening "$pid"; then
                show_status
                return 0
            fi
        fi
        i=$((i + 1))
        sleep 1
    done

    printf 'root-agent: agent did not start listening; last logs:\n' >&2
    journalctl -u "$root_unit" -n 30 --no-pager >&2 || true
    systemctl stop "$root_unit" 2>/dev/null || true
    systemctl reset-failed "$root_unit" 2>/dev/null || true
    if [ -f "$marker" ]; then
        rm -f "$marker"
        restore_gizlet || true
    fi
    exit 1
}

stop()
{
    if systemctl is-active --quiet "$root_unit" 2>/dev/null; then
        systemctl stop "$root_unit"
        printf 'stopped root agent %s\n' "$root_unit"
    fi
    systemctl reset-failed "$root_unit" 2>/dev/null || true

    if [ -f "$marker" ]; then
        rm -f "$marker"
        restore_gizlet
    else
        printf 'root agent was not started by this script; gizlet service state unchanged\n'
    fi
}

require_root
[ $# -eq 1 ] || usage

case $1 in
start)
    start
    ;;
stop)
    stop
    ;;
status)
    show_status
    ;;
*)
    usage
    ;;
esac
