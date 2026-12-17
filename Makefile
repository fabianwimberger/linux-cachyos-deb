SHELL   := /bin/bash
FLAVOR  ?= x64v4
FLAVORS := $(shell . ./kernel.env && echo $$FLAVORS)
IMAGE   ?= linux-cachyos-deb:$(shell . ./kernel.env && echo $$UBUNTU_SERIES)
PORT    ?= 8000

export FLAVOR

# The stages are strictly ordered and share the objtree, so they must never be
# taken as independent prerequisites and run concurrently.
.NOTPARALLEL:

.PHONY: bump image preflight fetch config build package repo sign profile profile-report profile-release bench bench-compare serve all everything clean distclean

# TAG=<CachyOS release tag>: pin its SHA-256, reset PKGREL, update SOURCE-OFFER.md, run check-release.sh
bump:       ; @bash scripts/bump.sh $(TAG)
image:      ; @docker build --build-arg LLVM_VERSION=$(shell . ./kernel.env && echo $$LLVM_VERSION) -t $(IMAGE) docker/
preflight:  ; @bash scripts/preflight.sh
fetch:      ; @bash scripts/fetch.sh
config:     ; @bash scripts/incontainer.sh bash scripts/configure.sh
build:      ; @bash scripts/incontainer.sh bash scripts/build.sh
package:    ; @bash scripts/incontainer.sh bash scripts/package.sh
repo:       ; @if command -v dpkg-scanpackages >/dev/null && command -v apt-ftparchive >/dev/null; then bash scripts/mkrepo.sh; else bash scripts/incontainer.sh bash scripts/mkrepo.sh; fi
sign:       ; @bash scripts/sign-repo.sh
# HOST=<ssh-host|local> SECS=<total> SEG=<per-segment>
profile:    ; @bash scripts/profile.sh $(HOST) $(SECS) $(SEG)
# MIN=<percent> — how much of the profile must still match the kernel
profile-report: ; @bash scripts/profile-report.sh $(MIN)
# Full one-shot on a new release: load -> record -> gate -> upload to CI repo.
# HOST=<ssh-host> SECS=<total, default 3600> SEG=<per-segment>
profile-release: ; @bash scripts/profile-release.sh $(HOST) $(SECS) $(SEG)
# HOST=<ssh-host> LABEL=<name, default uname -r> RUNS=<per metric, default 3>
#   -> profiles/bench-<LABEL>.txt
bench:      ; @bash scripts/bench.sh "$(HOST)" "$(LABEL)" "$(RUNS)"
# A=<bench file> B=<bench file> -> B relative to A
bench-compare: ; @bash scripts/bench.sh compare $(A) $(B)

# One flavor, end to end.
all:
	@for s in preflight fetch config build package; do $(MAKE) --no-print-directory $$s || exit 1; done

# Every flavor in kernel.env, then the repo index.
everything:
	@for s in preflight fetch; do $(MAKE) --no-print-directory $$s || exit 1; done
	@for f in $(FLAVORS); do \
	    for s in config build package; do \
	        $(MAKE) --no-print-directory FLAVOR=$$f $$s || exit 1; \
	    done; \
	done
	@for s in repo sign; do $(MAKE) --no-print-directory $$s || exit 1; done

serve:
	@echo "apt source for a test machine:"
	@echo "  deb [trusted=yes] http://$$(hostname -I | awk '{print $$1}'):$(PORT)/ ./"
	@cd repo && python3 -m http.server $(PORT) --bind 0.0.0.0

clean:      ; @rm -rf work out repo
distclean: clean
	@rm -rf src
