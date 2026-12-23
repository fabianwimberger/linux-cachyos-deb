#!/usr/bin/env bash
# Build the kernel and produce .debs. Runs in the container.
. "$(dirname "$0")/lib.sh"
require_flavor

[ -f "$OBJDIR/.config" ] || die "no config — run: make config"

export DEBEMAIL="${MAINTAINER#*<}"; DEBEMAIL="${DEBEMAIL%>}"
export DEBFULLNAME="${MAINTAINER%% <*}"
export KDEB_CHANGELOG_DIST="$UBUNTU_SERIES"

SOURCENAME=linux-cachyos
# The -dbg package is ~1.4 GB and costs an objcopy pass over every module.
# Debug info itself stays: DEBUG_INFO_BTF depends on !DEBUG_INFO_REDUCED, and
# vmlinux in work/ keeps its symbols.
export DEB_BUILD_PROFILES="pkg.$SOURCENAME.nokerneldbg"

MAKE=(make -C "$SRCDIR" O="$OBJDIR" LLVM="$LLVM_MAKE" LLVM_IAS=1 -j"$JOBS"
      LOCALVERSION="-cachyos-$FLAVOR"
      KDEB_PKGVERSION="$PKGVERSION"
      KDEB_SOURCENAME="$SOURCENAME")

# With CONFIG_AUTOFDO_CLANG=y and no profile, clang only adjusts debug info.
# Passing one turns on the optimisation. Absent is normal, not an error: it is
# how the kernel that a profile gets collected from is built.
if [ -n "${AUTOFDO_PROFILE:-}" ] && [ -f "$ROOT/$AUTOFDO_PROFILE" ]; then
    sha=$(sha256sum "$ROOT/$AUTOFDO_PROFILE" | cut -d' ' -f1)
    # kbuild rebuilds an object when its command line changes, but does not
    # track the profile's contents: with a fixed path, an incremental build
    # after a new profile would keep every object built with the old one. A
    # path named by content changes the command line whenever the profile does.
    if [ ! -f "$OBJDIR/autofdo-${sha:0:16}.afdo" ]; then
        rm -f "$OBJDIR"/autofdo-*.afdo
        # rust/Makefile builds helpers/helpers.o in a subdir whose .cmd kbuild
        # does not re-read on CLANG_AUTOFDO_PROFILE changes, leaving a stale
        # ProfileSummary bitcode flag that breaks the ThinLTO link.
        rm -f "$OBJDIR/rust/helpers/helpers.o" "$OBJDIR/rust/helpers/.helpers.o.cmd"
        cp "$ROOT/$AUTOFDO_PROFILE" "$OBJDIR/autofdo-${sha:0:16}.afdo"
    fi
    MAKE+=(CLANG_AUTOFDO_PROFILE="$OBJDIR/autofdo-${sha:0:16}.afdo")
    say "autofdo profile: $AUTOFDO_PROFILE (sha256 $sha)"
else
    say "autofdo profile: none (instrumented build, no optimisation applied)"
fi

mkdir -p "$OUTDIR"
say "building $KRELEASE on $JOBS threads"
# The progress filter drops compiler errors along with everything else, so a
# failed make has to print the end of the log itself. Only make's status
# counts. python3 -u flushes every line so CI logs stream live instead of
# sitting in stdio buffers until make exits.
rc=0
"${MAKE[@]}" bindeb-pkg 2>&1 | tee "$OBJDIR/build.log" | python3 -u -c '
import re, sys, time
sys.stdin.reconfigure(errors="replace")
step = re.compile(r"^\s*(CC|LD|AR|BTF|LTO|GEN|DPKG|INSTALL|dpkg-deb:)")
stage = re.compile(r"^\s*(LD\s+vmlinux|BTF\s+vmlinux|dpkg-deb:)")
t0, n = time.monotonic(), 0
for line in sys.stdin:
    if not step.search(line):
        continue
    n += 1
    if n % 250 == 0 or stage.search(line):
        dt = int(time.monotonic() - t0)
        print(f"   [{dt // 60:02d}:{dt % 60:02d}] ({n:5d}) {line.rstrip()}", flush=True)
' || rc=${PIPESTATUS[0]}
if [ "$rc" != 0 ]; then
    tail -n 100 "$OBJDIR/build.log" >&2
    die "build failed (make exit $rc) — full log in $OBJDIR/build.log"
fi

# bindeb-pkg writes into the objtree's parent for O= builds.
found=$(find "$ROOT/work" "$ROOT/src" -maxdepth 1 -name '*.deb' -newer "$OBJDIR/.config")
[ -n "$found" ] || die "no .debs produced — see $OBJDIR/build.log"

for deb in $found; do
    case "$(basename "$deb")" in
        # linux-libc-dev collides with Ubuntu's libc6-dev.
        linux-libc-dev_*|*-dbg_*) mv "$deb" "$OBJDIR/" ;;
        *) mv "$deb" "$OUTDIR/" ;;
    esac
done

say "packages:"
ls -1sh "$OUTDIR"
