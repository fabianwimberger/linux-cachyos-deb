#!/usr/bin/env bash
# Collect an AutoFDO profile from a machine running an instrumented kernel and
# convert it into $AUTOFDO_PROFILE.
#
#   scripts/profile.sh <host> [total-seconds] [segment-seconds]
#
# <host> is an ssh destination, or "local" to profile this machine. The kernel
# running there must be the one in work/$FLAVOR/, built with
# CONFIG_AUTOFDO_CLANG=y, because the profile is matched against its vmlinux.
#
# Recording is segmented and each segment is converted and discarded before the
# next starts, then the profiles are merged. A single long `perf record` with a
# branch stack produces a perf.data far larger than the profile derived from it
# — an hour can run to tens of GB — and segmenting bounds that to one segment at
# a time. Merging is the documented way to combine profiles, so a long run
# spanning several different workloads is preferable to one narrow one.
#
# AUTOFDO_LOAD_PIDFILE (set by scripts/profile-release.sh) names a pidfile on
# the target; the recording fails if that process is gone at a segment
# boundary, rather than quietly profiling an idle kernel.
. "$(dirname "$0")/lib.sh"
require_flavor

TARGET=${1:-}
TOTAL=${2:-1800}
SEGMENT=${3:-300}
[ -n "$TARGET" ] || die "usage: scripts/profile.sh <ssh-host|local> [total-seconds] [segment-seconds]"
[ "$SEGMENT" -gt 0 ] && [ "$TOTAL" -ge "$SEGMENT" ] || die "total ($TOTAL) must be >= segment ($SEGMENT), and segment > 0"

VMLINUX="$OBJDIR/vmlinux"
[ -f "$VMLINUX" ] || die "no $VMLINUX — the profile is matched against the running kernel's vmlinux"

# llvm-profgen ships with LLVM and is already in the build image, so no second
# image and no build of autofdo's create_llvm_prof, which vendors all of
# llvm-project. The kernel documentation treats the two as equivalent and notes
# llvm-profgen need not match the compiler version, only be LLVM 19 or newer.
IMAGE=${IMAGE:-linux-cachyos-deb:$UBUNTU_SERIES}
docker image inspect "$IMAGE" >/dev/null 2>&1 || die "image $IMAGE missing — run: make image"
indocker() { docker run --rm -v "$ROOT:/work" -w /work --user "$(id -u):$(id -g)" "$IMAGE" "$@"; }

# AMD PMCx0C4 (RETIRED_TAKEN_BRANCH_INSTRUCTIONS) or Intel's built-in
# BR_INST_RETIRED.NEAR_TAKEN, kernel side only. Ubuntu's perf is built without
# libpfm4 (--pfm-events), so AMD uses the raw encoding; auto-detected below
# when AUTOFDO_EVENT is unset.
EVENT=${AUTOFDO_EVENT:-}
# One sample per this many taken branches (500009 is the prime recommended in
# Documentation/dev-tools/autofdo.rst). Prime, so the sampling interval cannot
# lock step with a loop whose trip count divides a round number and keep
# landing on the same branch.
PERIOD=${AUTOFDO_PERIOD:-500009}
# llvm-profgen holds the whole vmlinux plus one segment's trace; a few GB each.
CONVERT_JOBS=${AUTOFDO_CONVERT_JOBS:-2}

# /var/tmp, not /tmp: /tmp is tmpfs on at least one target, and writing the
# recording into RAM competes with the workload being profiled.
# The host driving this may be on wifi, and a run spans an hour, so a momentary
# drop must not end the run: the recorder runs detached on the target and this
# side only polls it. Host-key checking is off, and the real known_hosts is
# never touched: this target's key legitimately changes whenever its kernel or
# OS gets reinstalled, which is routine for this kind of target.
SSH_OPTS=(-o BatchMode=yes -o ConnectTimeout=15 -o ConnectionAttempts=5
          -o ServerAliveInterval=15 -o ServerAliveCountMax=6
          -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR)
RUNDIR=/var/tmp/autofdo-run

retry() {
    local n=0
    until "$@"; do
        n=$((n + 1))
        [ "$n" -ge 5 ] && return 1
        say "retry $n/5 after failure: $1"
        sleep $((n * 10))
    done
}

run() { if [ "$TARGET" = local ]; then bash -c "$1"; else ssh "${SSH_OPTS[@]}" "$TARGET" "$1"; fi; }
put() { if [ "$TARGET" = local ]; then cp "$1" "$2"; else retry scp "${SSH_OPTS[@]}" -q "$1" "$TARGET:$2"; fi; }
fetch() {
    if [ "$TARGET" = local ]; then mv "$1" "$2"
    else retry scp "${SSH_OPTS[@]}" -q "$TARGET:$1" "$2" && run "rm -f $1"; fi
}

say "checking $TARGET"
detected_event=$(run '
     ev=
     if grep -qE "amd_lbr_v2| brs " /proc/cpuinfo; then
         ev=r0c4
     elif grep -q "GenuineIntel" /proc/cpuinfo && compgen -G "/sys/bus/event_source/devices/cpu*/caps/branches" >/dev/null; then
         ev=BR_INST_RETIRED.NEAR_TAKEN
     else
         echo "no hardware branch stack: AutoFDO needs AMD Zen 3 (BRS) / Zen 4+ (amd_lbr_v2) or Intel LBR" >&2
         exit 1
     fi
     command -v perf >/dev/null || { echo "perf not installed (apt install linux-tools-generic)" >&2; exit 1; }
     command -v zstd >/dev/null || { echo "zstd not installed" >&2; exit 1; }
     [ "$(sysctl -n kernel.perf_event_paranoid)" -le 0 ] || { echo "kernel.perf_event_paranoid must be <= 0; run: sudo sysctl -w kernel.perf_event_paranoid=-1" >&2; exit 1; }
     # With kptr_restrict set, /proc/kallsyms reads back as zeroes for a
     # non-root user, so perf cannot record the relocation reference symbol.
     # KASLR then leaves no way to map recorded runtime addresses onto
     # vmlinux, and the profile is silently worthless rather than wrong in any
     # visible way — perf only warns. Refuse instead.
     [ "$(sysctl -n kernel.kptr_restrict)" -eq 0 ] || { echo "kernel.kptr_restrict must be 0 so perf can record the KASLR relocation symbol; run: sudo sysctl -w kernel.kptr_restrict=0" >&2; exit 1; }
     # io_uring rings and perf -m 4M buffers are charged against RLIMIT_MEMLOCK;
     # at the 8 MB default fio'"'"'s io_uring jobs fail with ENOMEM and skip silently.
     [ "$(ulimit -l)" = unlimited ] || { echo "memlock limit is $(ulimit -l) KB; io_uring jobs would fail — see docs/PROFILING.md, base setup" >&2; exit 1; }
     grep -qE "^0+ " /proc/kallsyms && { echo "/proc/kallsyms reads as zeroes; kernel addresses are hidden and the profile cannot be mapped to vmlinux" >&2; exit 1; }
     echo "$ev"') \
    || die "target is not ready to profile"
[ -n "$EVENT" ] || EVENT=$detected_event

grep -q '^CONFIG_AUTOFDO_CLANG=y' "$OBJDIR/.config" \
    || die "work/$FLAVOR/.config lacks CONFIG_AUTOFDO_CLANG=y — a profile from an uninstrumented kernel is not usable"

# The release string only says which flavor and version runs there, not which
# build: rebuilding work/$FLAVOR after installing it on the target keeps the
# name and changes every address. The build ID is what must match.
running=$(retry run 'uname -r')
[ "$running" = "$KRELEASE" ] \
    || die "target runs $running but this is $FLAVOR ($KRELEASE) — profile and vmlinux must match"
local_id=$(indocker llvm-readelf -n "/work/work/$FLAVOR/vmlinux" | awk '/Build ID:/ {print $3; exit}')
# The GNU build-ID note, read directly: perf buildid-list -k prints nothing on
# kernels whose notes start with Xen entries, as ours do.
remote_id=$(run 'python3 -c "
import struct
d = open(\"/sys/kernel/notes\", \"rb\").read(); o = 0
while o + 12 <= len(d):
    n, s, t = struct.unpack_from(\"<III\", d, o); o += 12
    name = d[o:o + n]; o += (n + 3) & ~3
    if name == b\"GNU\\0\" and t == 3: print(d[o:o + s].hex())
    o += (s + 3) & ~3
"') || die "could not read the build ID on $TARGET"
[ -n "$local_id" ] || die "work/$FLAVOR/vmlinux has no build ID"
[ "$local_id" = "$remote_id" ] \
    || die "target kernel build ID ${remote_id:-<none>} is not work/$FLAVOR/vmlinux ($local_id) — install the kernel from work/$FLAVOR on the target"
say "build ID matches: $local_id"

segments=$(( (TOTAL + SEGMENT - 1) / SEGMENT ))
say "recording ${TOTAL}s on $TARGET in $segments segment(s) of ${SEGMENT}s (event $EVENT, period $PERIOD)"
[ -n "${AUTOFDO_LOAD_PIDFILE:-}" ] \
    || say "put real load on that machine — an idle recording profiles an idle kernel"

run "rm -rf $RUNDIR && mkdir -p $RUNDIR" || die "could not prepare target"
put "$ROOT/scripts/profile-record.sh" /var/tmp/profile-record.sh || die "could not copy the recorder to $TARGET"

# The recorder leads its own session, so its pid is its process group and one
# kill takes perf down with it if this side is interrupted.
finished=
stop_recorder() {
    [ -n "$finished" ] && return
    say "stopping the recorder on $TARGET"
    run "p=\$(cat $RUNDIR/record.pid 2>/dev/null) && kill -TERM -- -\$p 2>/dev/null; true" || true
}
trap stop_recorder EXIT

run "setsid nohup bash /var/tmp/profile-record.sh $RUNDIR $segments $SEGMENT $EVENT $PERIOD ${AUTOFDO_LOAD_PIDFILE:-} \
     < /dev/null > /var/tmp/profile-record.log 2>&1 &" \
    || die "could not start the recorder on $TARGET"

# Each segment also spends a while in perf script after recording; allow for it
# generously before giving up on a recorder that stopped reporting.
deadline=$(( $(date +%s) + segments * (SEGMENT + 900) + 300 ))
last=
while :; do
    sleep 30
    state=$(retry run "cat $RUNDIR/status 2>/dev/null; cat $RUNDIR/progress 2>/dev/null; \
                       p=\$(cat $RUNDIR/record.pid 2>/dev/null) && kill -0 \$p 2>/dev/null && echo alive || echo gone") \
        || die "lost contact with $TARGET"
    status=$(sed -n 1p <<<"$state")
    progress=$(sed -n 2p <<<"$state")
    case "$status" in
        done) break ;;
        failed*) die "recorder on $TARGET: ${status#failed: } (see /var/tmp/profile-record.log there)" ;;
    esac
    [ "$(tail -1 <<<"$state")" = alive ] || die "recorder on $TARGET died without reporting (see /var/tmp/profile-record.log there)"
    [ "$progress" != "$last" ] && say "$progress" && last=$progress
    [ "$(date +%s)" -lt "$deadline" ] || die "recording overran its deadline"
done
finished=1

say "recording complete, transferring"
run "cd $RUNDIR && rm -f status progress record.pid && tar -cf /var/tmp/autofdo-run.tar ." || die "could not pack traces"
fetch /var/tmp/autofdo-run.tar "$ROOT/profiles/autofdo-run.tar" || die "could not fetch traces"
run "rm -rf $RUNDIR /var/tmp/profile-record.sh"
say "transferred $(du -h "$ROOT/profiles/autofdo-run.tar" | cut -f1)"

rm -rf "$ROOT/profiles/traces" "$ROOT/profiles/parts"
mkdir -p "$ROOT/profiles/traces" "$ROOT/profiles/parts"
tar -xf "$ROOT/profiles/autofdo-run.tar" -C "$ROOT/profiles/traces"
rm -f "$ROOT/profiles/autofdo-run.tar"

# perf reports dropped samples on stderr and nowhere else.
if lost=$(grep -il 'lost' "$ROOT/profiles/traces"/*.log 2>/dev/null); then
    say "warning: perf reported lost samples in: $(xargs -n1 basename <<<"$lost" | tr '\n' ' ')"
    grep -ih 'lost' "$ROOT/profiles/traces"/*.log | sort | uniq -c | head -5 || true
fi

for i in $(seq 1 "$segments"); do
    [ -s "$ROOT/profiles/traces/$i.script.zst" ] || die "segment $i missing from the transferred traces"
done
# Monotonic second -> samples, joined against the load's phase markers by
# scripts/profile-release.sh.
cat "$ROOT/profiles/traces"/*.hist | sort -n > "$ROOT/profiles/samples.hist" \
    || die "segment sample histograms missing from the transferred traces"

say "converting $segments segment(s), $CONVERT_JOBS at a time"
# --format=extbinary --populate-profile-symbol-list records vmlinux's full
# function list so Clang marks unsampled vmlinux functions truly cold (0) while
# leaving .ko module symbols unknown (-1). --load-function-from-symbol covers
# .S assembly routines lacking DWARF subprograms under -gmlt, and
# --infer-missing-frames reconstructs frames elided by -O3/ThinLTO tail calls.
seq 1 "$segments" | xargs -P "$CONVERT_JOBS" -I{} \
    docker run --rm -v "$ROOT:/work" -w /work --user "$(id -u):$(id -g)" "$IMAGE" bash -c '
        set -euo pipefail
        zstd -d -q -f "profiles/traces/{}.script.zst" -o "profiles/traces/{}.script"
        llvm-profgen --kernel --format=extbinary \
            --populate-profile-symbol-list \
            --load-function-from-symbol \
            --infer-missing-frames \
            --binary="work/$0/vmlinux" \
            --perfscript="profiles/traces/{}.script" -o "profiles/parts/{}.afdo"
        rm -f "profiles/traces/{}.script"
        [ -s "profiles/parts/{}.afdo" ]' "$FLAVOR" \
    || die "llvm-profgen failed on at least one segment"
rm -rf "$ROOT/profiles/traces"

say "merging $segments profile(s)"
indocker bash -c "llvm-profdata merge --sample --extbinary -o '/work/$AUTOFDO_PROFILE' /work/profiles/parts/*.afdo" \
    || die "llvm-profdata merge failed"
rm -rf "$ROOT/profiles/parts"

# Provenance travels with the profile into the profiles repo, so a later build
# can tell what it is applying. profile-report.sh adds SAMPLES and FUNCTIONS.
{
    echo "CACHY_TAG=$CACHY_TAG"
    echo "KRELEASE=$KRELEASE"
    echo "FLAVOR=$FLAVOR"
    echo "BUILD_ID=$local_id"
    echo "RECORDED_SECONDS=$((segments * SEGMENT))"
    echo "EVENT=$EVENT"
    echo "PERIOD=$PERIOD"
    echo "LLVM=\"$(indocker llvm-profgen --version | awk '/version/ {print $NF; exit}')\""
    echo "DATE=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
} > "$ROOT/$AUTOFDO_PROFILE.meta"

say "wrote $AUTOFDO_PROFILE ($(du -h "$ROOT/$AUTOFDO_PROFILE" | cut -f1))"
say "rebuild to apply it: make FLAVOR=$FLAVOR build package"
