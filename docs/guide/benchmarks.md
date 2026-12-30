---
icon: lucide/gauge
---

# Benchmarks

Scheduler-, VM- and IPC-heavy loads mostly gain, futex loses, and pure CPU work barely changes.

| Result | Benchmarks |
|---|---|
| Clear gains | hackbench (`sched messaging`) +21%, `stress-ng` pipe +146%, brk +56%, page fault +24%, parallel C build +10% |
| Clear loss | `stress-ng` futex −35% |
| About the same | `openssl sha256` +0.0%, `sysbench cpu` −2.3%, fio disk QD32 −0.0% |
| Large but unreliable † | `iperf3` 4 streams −60%, `stress-ng sock` −42%, `stress-ng epoll` +41% |

<figure markdown="span">
  ![Change per benchmark, gains and losses](../assets/benchmarks-light.svg#only-light){ width="480" }
  ![Change per benchmark, gains and losses](../assets/benchmarks-dark.svg#only-dark){ width="480" }
</figure>

The kernel is also four upstream releases ahead (7.4 against 7.0), so part of any difference is upstream rather than this build.

## All results

Positive means the CachyOS kernel is better.

| Metric | Stock | CachyOS | Δ |
|---|---|---|---|
| openssl sha256 (userspace control) | 2446 MB/s | 2447 MB/s | +0.0% |
| sysbench cpu (userspace control) | 43171/s | 42177/s | −2.3% |
| sysbench memory | 12317 MiB/s | 12449 MiB/s | +1.1% |
| sysbench threads | 97872 | 108070 | **+10%** |
| perf bench syscall | 0.0408 µs | 0.0388 µs | +4.9% |
| perf bench sched pipe † | 1.74 µs | 1.50 µs | **+14%** |
| perf bench sched messaging | 1.66 s | 1.31 s | **+21%** |
| stress-ng pipe | 6.48 M/s | 15.92 M/s | **+146%** |
| stress-ng context switch | 5.43 M/s | 6.02 M/s | **+11%** |
| stress-ng sock † | 9819/s | 5691/s | **−42%** |
| stress-ng brk | 1.44 M/s | 2.25 M/s | **+56%** |
| stress-ng page fault | 328503/s | 407172/s | **+24%** |
| stress-ng mmap | 1305/s | 1445/s | **+11%** |
| stress-ng open | 496226/s | 517636/s | +4.3% |
| stress-ng futex | 2.61 M/s | 1.70 M/s | **−35%** |
| stress-ng epoll † | 12968/s | 18290/s | **+41%** |
| stress-ng fork † | 27447/s | 33489/s | **+22%** |
| stress-ng exec † | 3758/s | 4544/s | **+21%** |
| fio tmpfs 4k randread | 6.01 M IOPS | 5.83 M IOPS | −3.0% |
| fio disk 4k randread, QD1 † | 9203 IOPS | 9506 IOPS | +3.3% |
| fio disk 4k randread, io_uring QD32 | 91134 IOPS | 91128 IOPS | −0.0% |
| iperf3 loopback, 1 stream † | 125 Gbit/s | 143 Gbit/s | **+15%** |
| iperf3 loopback, 4 streams † | 283 Gbit/s | 113 Gbit/s | **−60%** |
| parallel C build, 2000 files | 3.84 s | 3.45 s | **+10%** |

## Method

Bare metal, AMD Ryzen AI 9 365 (Zen 5, 20 threads) on Ubuntu 26.04: the stock `7.0.0-48-generic` kernel against `7.4.0-cachyos-znver4` from this repo with the AutoFDO profile this release applies. Both at the same clocks and power settings (`amd-pstate-epp`, `balance_performance`, on AC). Each value is the median of five runs.

The `openssl sha256` userspace control stays within 0.1%; `sysbench cpu` moved −2.3% across runs.

Reproduce on any machine you can reach over ssh, once per kernel:

```bash
make bench HOST=<user>@<host> LABEL=stock RUNS=5
make bench HOST=<user>@<host> LABEL=cachyos RUNS=5
make bench-compare A=profiles/bench-stock.txt B=profiles/bench-cachyos.txt
```

## Unreliable rows

Rows marked † are not reliable on
this CPU: it has two L3 domains of unequal cores (four Zen 5 at 5.1 GHz, six
Zen 5c at 3.3 GHz), so single- and few-threaded results depend on where the
scheduler happens to place the task, and a repeat run of the same kernel moved
them by 15–50%. On `7.4.0-cachyos-znver4`, unpinned `stress-ng sock` and
`iperf3 -P 4` split communicating pairs across the two L3 domains: pinning
both sides to one domain recovers `stress-ng sock` to 11.4k/s (Zen 5) and
11.7k/s (Zen 5c), and `iperf3 -P 4` to 359 Gbit/s (Zen 5) and 258 Gbit/s
(Zen 5c), whereas forcing client and server onto opposite domains drops
`iperf3 -P 4` to 90.6 Gbit/s.
The unmarked rows repeat within a few percent.

## Where the differences come from

Switching the CachyOS scheduling choices back to Ubuntu's one at a time, at
runtime, on this kernel (five interleaved rounds) confirms none of them as
the cause of a clear loss:

- **Full preemption** (`PREEMPT`, Ubuntu `PREEMPT_LAZY`): lazy wins futex
  back by 13% but loses 6–7% on context switches and hackbench. A trade-off,
  not a fix.
- **Piece-Of-Cake idle selector** (`SCHED_POC_SELECTOR`) and **cache-aware
  balancing** (`SCHED_CACHE`): turning either off costs hackbench about 6%
  and changes nothing else beyond the noise.
- **Transparent huge pages always on** (Ubuntu `madvise`): no stable effect.

The broad gains (threads, pipe, sockets, page faults, the build) come with the
kernel as a whole: CachyOS's scheduler and preemption choices, ThinLTO,
`-O3`, `-march=znver4`, AutoFDO, ORC unwinding instead of frame pointers, and
dropping Ubuntu's runtime UBSAN and debug checks (`LATENCYTOP`, `X86_DEBUG_FPU`,
`DEBUG_VFS`).
