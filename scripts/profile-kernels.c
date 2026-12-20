// Targeted Linux kernel-path exercisers for scripts/profile-load.sh.
//
//   prf-kwork <vm|ipc|uring|vfs|net|sandbox> <seconds> [dir]
//
// Compiled once during unrecorded load setup with `cc -O2 -pthread`. Covers
// built-in vmlinux fast paths that generic CLI benchmarks either miss or
// pollute (for example, stress-ng --madvise reading /proc/self/smaps):
//   vm       2 MiB THP faults, huge-zero-folio reads, PMD splits via 4 KiB
//            MADV_DONTNEED/MADV_FREE holes, VMA maple-tree split/merge via
//            mprotect, mremap growth, shmem MADV_HUGEPAGE, and COW fork faults
//   ipc      futex_waitv multi-waiter sync, optional /dev/ntsync ioctls, and
//            AF_UNIX stream/seqpacket epoll loops passing SCM_RIGHTS memfds
//   uring    raw io_uring socket POLL_ADD + SEND/RECV and buffered file
//            OPENAT/WRITE/READ/STATX/FSYNC/CLOSE
//   vfs      live inotify watcher thread + parallel getdents64, statx, xattr,
//            fallocate, atomic renameat2, copy_file_range, fcntl/flock locks
//   net      IPPROTO_MPTCP streams, SO_ATTACH_FILTER cBPF->eBPF JIT packet
//            filtering, and batched UDP sendmmsg/recvmmsg
//   sandbox  clone3(CLONE_PIDFD) + epoll/waitid(P_PIDFD) + close_range +
//            Landlock filesystem rulesets + seccomp-BPF syscall filters
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/futex.h>
#include <linux/io_uring.h>
#include <linux/landlock.h>
#include <linux/sched.h>
#include <linux/seccomp.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/file.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <time.h>
#include <unistd.h>

#ifndef IPPROTO_MPTCP
#define IPPROTO_MPTCP 262
#endif

#ifndef FUTEX_32
#define FUTEX_32 2
#endif

#ifndef __NR_futex_waitv
#define __NR_futex_waitv 449
#endif

#ifndef __NR_close_range
#define __NR_close_range 436
#endif

#ifndef __NR_landlock_create_ruleset
#define __NR_landlock_create_ruleset 444
#define __NR_landlock_add_rule 445
#define __NR_landlock_restrict_self 446
#endif

struct prf_ntsync_sem_args { uint32_t count, max; };
struct prf_ntsync_wait_args {
    uint64_t timeout, objs;
    uint32_t count, index, flags, owner, alert, pad;
};
#define PRF_NTSYNC_CREATE_SEM  _IOW('N', 0x80, struct prf_ntsync_sem_args)
#define PRF_NTSYNC_SEM_RELEASE _IOWR('N', 0x81, uint32_t)
#define PRF_NTSYNC_WAIT_ANY    _IOWR('N', 0x82, struct prf_ntsync_wait_args)

struct prf_futex_waitv {
    uint64_t val;
    uint64_t uaddr;
    uint32_t flags;
    uint32_t __reserved;
};

static double now_mono(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static int clamp_threads(int max_t) {
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    if (n < 2)
        n = 2;
    return n > max_t ? max_t : (int)n;
}

/* ---- vm: THP, PMD split, maple-tree mprotect, mremap, shmem huge, COW --- */

struct vm_ctx {
    double deadline;
    int id;
};

static void *vm_worker(void *arg) {
    struct vm_ctx *ctx = arg;
    const size_t hp = 2UL << 20;
    const size_t arena_sz = 32UL << 20;
    const size_t alloc_sz = arena_sz + hp;

    int sfd = memfd_create("prf-thp-shmem", MFD_CLOEXEC);
    if (sfd >= 0 && ftruncate(sfd, (off_t)(16UL << 20)) != 0) {
        close(sfd);
        sfd = -1;
    }

    unsigned iter = 0;
    while (now_mono() < ctx->deadline) {
        void *raw = mmap(NULL, alloc_sz, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (raw == MAP_FAILED)
            break;
        uintptr_t aligned = ((uintptr_t)raw + hp - 1) & ~(hp - 1);
        volatile uint8_t *p = (volatile uint8_t *)aligned;
        if (aligned > (uintptr_t)raw)
            munmap(raw, aligned - (uintptr_t)raw);
        size_t tail = ((uintptr_t)raw + alloc_sz) - (aligned + arena_sz);
        if (tail > 0)
            munmap((void *)(aligned + arena_sz), tail);

        madvise((void *)p, arena_sz, MADV_HUGEPAGE);
        /* Read-before-write touches the persistent huge zero folio. */
        uint64_t sink = 0;
        for (size_t off = 0; off < arena_sz; off += hp)
            sink += p[off];
        /* Write every 2 MiB region to fault in anonymous THP PMDs. */
        for (size_t off = 0; off < arena_sz; off += 64 * 1024)
            p[off] = (uint8_t)(iter + (off >> 16) + sink);

        /* Punch 4 KiB holes inside 2 MiB pages to trigger __split_huge_pmd. */
        for (size_t off = 4096; off < arena_sz; off += hp) {
            madvise((void *)(p + off), 4096, MADV_DONTNEED);
            if ((off & hp) && (iter & 1)) {
                madvise((void *)(p + off + 8192), 4096, MADV_FREE);
            }
            p[off] = 0x5a;
        }

        /* Alternating mprotect splits and merges maple-tree VMAs. */
        for (size_t off = 0; off < arena_sz; off += 128 * 1024)
            mprotect((void *)(p + off), 64 * 1024, PROT_READ);
        for (size_t off = 0; off < arena_sz; off += 128 * 1024) {
            mprotect((void *)(p + off), 64 * 1024, PROT_READ | PROT_WRITE);
            p[off] ^= 1;
        }

        /* Arena growth via mremap exercises page-table moves. */
        size_t grow_sz = 8UL << 20;
        void *g = mmap(NULL, grow_sz, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (g != MAP_FAILED) {
            madvise(g, grow_sz, MADV_HUGEPAGE);
            for (size_t off = 0; off < grow_sz; off += 64 * 1024)
                ((volatile uint8_t *)g)[off] = 1;
            void *g2 = mremap(g, grow_sz, 24UL << 20, MREMAP_MAYMOVE);
            if (g2 != MAP_FAILED) {
                ((volatile uint8_t *)g2)[16UL << 20] = 2;
                munmap(g2, 24UL << 20);
            } else {
                munmap(g, grow_sz);
            }
        }

        /* Shared memfd with MADV_HUGEPAGE hits shmem huge-folio allocation. */
        if (sfd >= 0) {
            void *sm = mmap(NULL, 16UL << 20, PROT_READ | PROT_WRITE,
                            MAP_SHARED, sfd, 0);
            if (sm != MAP_FAILED) {
                madvise(sm, 16UL << 20, MADV_HUGEPAGE);
                for (size_t off = 0; off < (16UL << 20); off += 128 * 1024)
                    ((volatile uint8_t *)sm)[off] = (uint8_t)iter;
                madvise(sm, 2UL << 20, MADV_DONTNEED);
                munmap(sm, 16UL << 20);
            }
        }

        /* Copy-on-write across both 2 MiB THP and split 4 KiB PTEs. */
        if (ctx->id == 0 && (iter % 4 == 0)) {
            pid_t pid = fork();
            if (pid == 0) {
                for (size_t off = 0; off < arena_sz; off += 256 * 1024)
                    p[off] ^= 0xff;
                _exit(0);
            } else if (pid > 0) {
                waitpid(pid, NULL, 0);
            }
        }

        munmap((void *)p, arena_sz);
        iter++;
    }

    if (sfd >= 0)
        close(sfd);
    return NULL;
}

static int run_vm(double seconds) {
    int nth = clamp_threads(6);
    pthread_t th[6];
    struct vm_ctx ctx[6];
    double dl = now_mono() + seconds;
    for (int i = 0; i < nth; i++) {
        ctx[i].deadline = dl;
        ctx[i].id = i;
        pthread_create(&th[i], NULL, vm_worker, &ctx[i]);
    }
    for (int i = 0; i < nth; i++)
        pthread_join(th[i], NULL);
    return 0;
}

/* ---- ipc: futex_waitv + AF_UNIX stream/seqpacket + SCM_RIGHTS memfds ---- */

struct futexv_shared {
    _Atomic uint32_t slots[4];
    double deadline;
};

static void *futexv_waiter(void *arg) {
    struct futexv_shared *sh = arg;
    while (now_mono() < sh->deadline) {
        struct prf_futex_waitv wv[4];
        for (int i = 0; i < 4; i++) {
            wv[i].val = atomic_load_explicit(&sh->slots[i], memory_order_relaxed);
            wv[i].uaddr = (uintptr_t)&sh->slots[i];
            wv[i].flags = FUTEX_32 | FUTEX_PRIVATE_FLAG;
            wv[i].__reserved = 0;
        }
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        ts.tv_nsec += 500000;
        if (ts.tv_nsec >= 1000000000L) {
            ts.tv_sec += 1;
            ts.tv_nsec -= 1000000000L;
        }
        if (syscall(__NR_futex_waitv, wv, 4, 0, &ts, CLOCK_MONOTONIC) < 0 &&
            errno == ENOSYS)
            return NULL;
    }
    return NULL;
}

static void *futexv_waker(void *arg) {
    struct futexv_shared *sh = arg;
    unsigned i = 0;
    while (now_mono() < sh->deadline) {
        int idx = (int)(i++ & 3U);
        atomic_fetch_add_explicit(&sh->slots[idx], 1, memory_order_release);
        syscall(SYS_futex, &sh->slots[idx], FUTEX_WAKE_PRIVATE, 2, NULL, NULL, 0);
        if ((i & 63U) == 0)
            sched_yield();
    }
    return NULL;
}

struct unix_scm_ctx {
    int fd;
    int sender;
    double deadline;
};

static void *unix_scm_worker(void *arg) {
    struct unix_scm_ctx *c = arg;
    int ep = epoll_create1(EPOLL_CLOEXEC);
    if (ep < 0)
        return NULL;
    struct epoll_event ev = {
        .events = (c->sender ? EPOLLOUT : EPOLLIN) | EPOLLET,
        .data.fd = c->fd,
    };
    epoll_ctl(ep, EPOLL_CTL_ADD, c->fd, &ev);

    int mfd = c->sender ? memfd_create("prf-scm", MFD_CLOEXEC) : -1;
    char payload[512];
    memset(payload, 'x', sizeof(payload));
    unsigned n = 0;

    while (now_mono() < c->deadline) {
        char cbuf[CMSG_SPACE(sizeof(int))];
        memset(cbuf, 0, sizeof(cbuf));
        struct iovec iov = { .iov_base = payload, .iov_len = sizeof(payload) };
        struct msghdr msg = { .msg_iov = &iov, .msg_iovlen = 1 };

        if (c->sender) {
            if (mfd >= 0 && (n++ % 4 == 0)) {
                msg.msg_control = cbuf;
                msg.msg_controllen = sizeof(cbuf);
                struct cmsghdr *cm = CMSG_FIRSTHDR(&msg);
                cm->cmsg_level = SOL_SOCKET;
                cm->cmsg_type = SCM_RIGHTS;
                cm->cmsg_len = CMSG_LEN(sizeof(int));
                memcpy(CMSG_DATA(cm), &mfd, sizeof(int));
            }
            if (sendmsg(c->fd, &msg, MSG_NOSIGNAL | MSG_DONTWAIT) < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    struct epoll_event out;
                    epoll_wait(ep, &out, 1, 2);
                } else {
                    break;
                }
            }
        } else {
            msg.msg_control = cbuf;
            msg.msg_controllen = sizeof(cbuf);
            ssize_t r = recvmsg(c->fd, &msg, MSG_DONTWAIT | MSG_CMSG_CLOEXEC);
            if (r > 0) {
                for (struct cmsghdr *cm = CMSG_FIRSTHDR(&msg); cm;
                     cm = CMSG_NXTHDR(&msg, cm)) {
                    if (cm->cmsg_level == SOL_SOCKET && cm->cmsg_type == SCM_RIGHTS) {
                        int rfd = -1;
                        memcpy(&rfd, CMSG_DATA(cm), sizeof(int));
                        if (rfd >= 0)
                            close(rfd);
                    }
                }
            } else if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                struct epoll_event out;
                epoll_wait(ep, &out, 1, 2);
            } else {
                break;
            }
        }
    }

    if (mfd >= 0)
        close(mfd);
    close(ep);
    return NULL;
}

static void *ntsync_worker(void *arg) {
    double dl = *(double *)arg;
    int dev = open("/dev/ntsync", O_RDONLY | O_CLOEXEC);
    if (dev < 0)
        return NULL;
    struct prf_ntsync_sem_args sa = { .count = 0, .max = 1024 };
    int sem = ioctl(dev, PRF_NTSYNC_CREATE_SEM, &sa);
    if (sem < 0) {
        close(dev);
        return NULL;
    }
    while (now_mono() < dl) {
        uint32_t add = 1;
        (void)ioctl(sem, PRF_NTSYNC_SEM_RELEASE, &add);
        int objs[1] = { sem };
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        uint64_t tns = (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec + 500000ULL;
        struct prf_ntsync_wait_args wa = {
            .timeout = tns, .objs = (uintptr_t)objs, .count = 1
        };
        (void)ioctl(dev, PRF_NTSYNC_WAIT_ANY, &wa);
    }
    close(sem);
    close(dev);
    return NULL;
}

static int run_ipc(double seconds) {
    double dl = now_mono() + seconds;
    struct futexv_shared sh = { .deadline = dl };
    pthread_t fw[4], fk[2], nt;
    for (int i = 0; i < 4; i++)
        pthread_create(&fw[i], NULL, futexv_waiter, &sh);
    for (int i = 0; i < 2; i++)
        pthread_create(&fk[i], NULL, futexv_waker, &sh);
    pthread_create(&nt, NULL, ntsync_worker, &dl);

    int pairs[4][2];
    pthread_t ut[8];
    struct unix_scm_ctx uctx[8];
    int up = 0;
    for (int i = 0; i < 4; i++) {
        int stype = (i & 1) ? SOCK_SEQPACKET : SOCK_STREAM;
        if (socketpair(AF_UNIX, stype | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, pairs[up]) == 0) {
            uctx[up * 2] = (struct unix_scm_ctx){ pairs[up][0], 1, dl };
            uctx[up * 2 + 1] = (struct unix_scm_ctx){ pairs[up][1], 0, dl };
            pthread_create(&ut[up * 2], NULL, unix_scm_worker, &uctx[up * 2]);
            pthread_create(&ut[up * 2 + 1], NULL, unix_scm_worker, &uctx[up * 2 + 1]);
            up++;
        }
    }

    for (int i = 0; i < 2; i++)
        pthread_join(fk[i], NULL);
    for (int i = 0; i < 4; i++)
        pthread_join(fw[i], NULL);
    pthread_join(nt, NULL);
    for (int i = 0; i < up; i++) {
        shutdown(pairs[i][0], SHUT_RDWR);
        shutdown(pairs[i][1], SHUT_RDWR);
        pthread_join(ut[i * 2], NULL);
        pthread_join(ut[i * 2 + 1], NULL);
        close(pairs[i][0]);
        close(pairs[i][1]);
    }
    return 0;
}

/* ---- uring: socket POLL_ADD/SEND/RECV + buffered file OPENAT/RW/STATX --- */

struct uring_ring {
    int fd;
    void *sq_ptr, *cq_ptr;
    size_t sq_sz, cq_sz, sqes_sz;
    struct io_uring_sqe *sqes;
    unsigned *sq_head, *sq_tail, *sq_mask, *sq_array;
    unsigned *cq_head, *cq_tail, *cq_mask;
    struct io_uring_cqe *cqes;
};

static int uring_init(struct uring_ring *r, unsigned entries, unsigned setup_flags) {
    memset(r, 0, sizeof(*r));
    struct io_uring_params p;
    memset(&p, 0, sizeof(p));
    p.flags = setup_flags;
    r->fd = (int)syscall(__NR_io_uring_setup, entries, &p);
    if (r->fd < 0 && setup_flags != 0) {
        memset(&p, 0, sizeof(p));
        r->fd = (int)syscall(__NR_io_uring_setup, entries, &p);
    }
    if (r->fd < 0)
        return -1;

    r->sq_sz = p.sq_off.array + p.sq_entries * sizeof(unsigned);
    r->cq_sz = p.cq_off.cqes + p.cq_entries * sizeof(struct io_uring_cqe);
    if (p.features & IORING_FEAT_SINGLE_MMAP) {
        if (r->cq_sz > r->sq_sz)
            r->sq_sz = r->cq_sz;
        r->cq_sz = r->sq_sz;
    }
    r->sq_ptr = mmap(NULL, r->sq_sz, PROT_READ | PROT_WRITE,
                     MAP_SHARED | MAP_POPULATE, r->fd, IORING_OFF_SQ_RING);
    if (r->sq_ptr == MAP_FAILED) {
        close(r->fd);
        return -1;
    }
    if (p.features & IORING_FEAT_SINGLE_MMAP) {
        r->cq_ptr = r->sq_ptr;
    } else {
        r->cq_ptr = mmap(NULL, r->cq_sz, PROT_READ | PROT_WRITE,
                         MAP_SHARED | MAP_POPULATE, r->fd, IORING_OFF_CQ_RING);
        if (r->cq_ptr == MAP_FAILED) {
            munmap(r->sq_ptr, r->sq_sz);
            close(r->fd);
            return -1;
        }
    }
    r->sqes_sz = p.sq_entries * sizeof(struct io_uring_sqe);
    r->sqes = mmap(NULL, r->sqes_sz, PROT_READ | PROT_WRITE,
                   MAP_SHARED | MAP_POPULATE, r->fd, IORING_OFF_SQES);
    if (r->sqes == MAP_FAILED) {
        if (r->cq_ptr != r->sq_ptr)
            munmap(r->cq_ptr, r->cq_sz);
        munmap(r->sq_ptr, r->sq_sz);
        close(r->fd);
        return -1;
    }

    r->sq_head = (unsigned *)((char *)r->sq_ptr + p.sq_off.head);
    r->sq_tail = (unsigned *)((char *)r->sq_ptr + p.sq_off.tail);
    r->sq_mask = (unsigned *)((char *)r->sq_ptr + p.sq_off.ring_mask);
    r->sq_array = (unsigned *)((char *)r->sq_ptr + p.sq_off.array);
    r->cq_head = (unsigned *)((char *)r->cq_ptr + p.cq_off.head);
    r->cq_tail = (unsigned *)((char *)r->cq_ptr + p.cq_off.tail);
    r->cq_mask = (unsigned *)((char *)r->cq_ptr + p.cq_off.ring_mask);
    r->cqes = (struct io_uring_cqe *)((char *)r->cq_ptr + p.cq_off.cqes);
    return 0;
}

static void uring_destroy(struct uring_ring *r) {
    munmap(r->sqes, r->sqes_sz);
    if (r->cq_ptr != r->sq_ptr)
        munmap(r->cq_ptr, r->cq_sz);
    munmap(r->sq_ptr, r->sq_sz);
    close(r->fd);
}

static struct io_uring_sqe *uring_get_sqe(struct uring_ring *r) {
    unsigned tail = *r->sq_tail;
    unsigned idx = tail & *r->sq_mask;
    struct io_uring_sqe *sqe = &r->sqes[idx];
    memset(sqe, 0, sizeof(*sqe));
    r->sq_array[idx] = idx;
    __atomic_store_n(r->sq_tail, tail + 1, __ATOMIC_RELEASE);
    return sqe;
}

static void uring_drain(struct uring_ring *r, unsigned want) {
    if (syscall(__NR_io_uring_enter, r->fd, want, want, IORING_ENTER_GETEVENTS,
                NULL, 0) < 0)
        return;
    unsigned head = __atomic_load_n(r->cq_head, __ATOMIC_ACQUIRE);
    unsigned tail = __atomic_load_n(r->cq_tail, __ATOMIC_ACQUIRE);
    while (head != tail)
        head++;
    __atomic_store_n(r->cq_head, head, __ATOMIC_RELEASE);
}

struct uring_ctx {
    double deadline;
    const char *dir;
    int id;
    _Atomic int ok;
};

static void *uring_worker(void *arg) {
    struct uring_ctx *ctx = arg;
    struct uring_ring r;
    unsigned sflags = 0;
#ifdef IORING_SETUP_COOP_TASKRUN
    if (ctx->id & 1)
        sflags |= IORING_SETUP_COOP_TASKRUN;
#endif
#ifdef IORING_SETUP_SINGLE_ISSUER
    if (ctx->id & 1)
        sflags |= IORING_SETUP_SINGLE_ISSUER;
#endif
    if (uring_init(&r, 32, sflags) != 0)
        return NULL;

    int sp[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, sp) != 0) {
        uring_destroy(&r);
        return NULL;
    }

    char path[512];
    snprintf(path, sizeof(path), "%s/uring-%d.dat", ctx->dir, ctx->id);
    int ffd = open(path, O_CREAT | O_RDWR | O_TRUNC | O_CLOEXEC, 0600);
    if (ffd < 0) {
        close(sp[0]);
        close(sp[1]);
        uring_destroy(&r);
        return NULL;
    }

    char wbuf[4096], rbuf[4096], sbuf[1024], rcvbuf[1024];
    memset(wbuf, 'u', sizeof(wbuf));
    memset(sbuf, 's', sizeof(sbuf));
    struct statx stx;
    unsigned iter = 0;

    while (now_mono() < ctx->deadline) {
        struct io_uring_sqe *sqe;

        sqe = uring_get_sqe(&r);
        sqe->opcode = IORING_OP_POLL_ADD;
        sqe->flags = IOSQE_IO_LINK;
        sqe->fd = sp[0];
        sqe->poll32_events = 0x0004; /* POLLOUT */

        sqe = uring_get_sqe(&r);
        sqe->opcode = IORING_OP_SEND;
        sqe->flags = IOSQE_IO_LINK;
        sqe->fd = sp[0];
        sqe->addr = (uintptr_t)sbuf;
        sqe->len = sizeof(sbuf);
        sqe->msg_flags = MSG_NOSIGNAL;

        sqe = uring_get_sqe(&r);
        sqe->opcode = IORING_OP_RECV;
        sqe->fd = sp[1];
        sqe->addr = (uintptr_t)rcvbuf;
        sqe->len = sizeof(rcvbuf);

        sqe = uring_get_sqe(&r);
        sqe->opcode = IORING_OP_WRITE;
        sqe->flags = IOSQE_IO_LINK;
        sqe->fd = ffd;
        sqe->addr = (uintptr_t)wbuf;
        sqe->len = sizeof(wbuf);
        sqe->off = (uint64_t)((iter & 63U) * sizeof(wbuf));

        sqe = uring_get_sqe(&r);
        sqe->opcode = IORING_OP_READ;
        sqe->fd = ffd;
        sqe->addr = (uintptr_t)rbuf;
        sqe->len = sizeof(rbuf);
        sqe->off = (uint64_t)((iter & 63U) * sizeof(wbuf));

        sqe = uring_get_sqe(&r);
        sqe->opcode = IORING_OP_STATX;
        sqe->fd = AT_FDCWD;
        sqe->addr = (uintptr_t)path;
        sqe->len = STATX_BASIC_STATS;
        sqe->off = (uintptr_t)&stx;

        unsigned submitted = 6;
        if ((iter & 31U) == 0) {
            sqe = uring_get_sqe(&r);
            sqe->opcode = IORING_OP_FSYNC;
            sqe->fd = ffd;
            submitted++;
        }

        uring_drain(&r, submitted);
        iter++;
    }

    atomic_store(&ctx->ok, 1);
    close(ffd);
    unlink(path);
    close(sp[0]);
    close(sp[1]);
    uring_destroy(&r);
    return NULL;
}

static int run_uring(double seconds, const char *dir) {
    int nth = clamp_threads(4);
    pthread_t th[4];
    struct uring_ctx ctx[4];
    double dl = now_mono() + seconds;
    for (int i = 0; i < nth; i++) {
        ctx[i] = (struct uring_ctx){ .deadline = dl, .dir = dir, .id = i, .ok = 0 };
        pthread_create(&th[i], NULL, uring_worker, &ctx[i]);
    }
    int any = 0;
    for (int i = 0; i < nth; i++) {
        pthread_join(th[i], NULL);
        if (atomic_load(&ctx[i].ok))
            any = 1;
    }
    return any ? 0 : 1;
}

/* ---- vfs: inotify + getdents64 + statx + xattr + renameat2 + locks ------ */

struct vfs_ctx {
    double deadline;
    const char *root;
    int lock_fd;
    int id;
    int nth;
};

static void *inotify_drainer(void *arg) {
    struct vfs_ctx *ctx = arg;
    int ifd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (ifd < 0)
        return NULL;
    char sub[512];
    for (int d = 0; d < 64; d++) {
        snprintf(sub, sizeof(sub), "%s/d%d", ctx->root, d);
        inotify_add_watch(ifd, sub,
                          IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO |
                          IN_MODIFY | IN_ATTRIB | IN_OPEN | IN_CLOSE_WRITE);
    }
    int ep = epoll_create1(EPOLL_CLOEXEC);
    if (ep >= 0) {
        struct epoll_event ev = { .events = EPOLLIN, .data.fd = ifd };
        epoll_ctl(ep, EPOLL_CTL_ADD, ifd, &ev);
    }
    char buf[8192];
    while (now_mono() < ctx->deadline) {
        if (ep >= 0) {
            struct epoll_event out;
            epoll_wait(ep, &out, 1, 10);
        }
        while (read(ifd, buf, sizeof(buf)) > 0) {
        }
    }
    if (ep >= 0)
        close(ep);
    close(ifd);
    return NULL;
}

static void *vfs_worker(void *arg) {
    struct vfs_ctx *ctx = arg;
    char text[2048];
    for (size_t i = 0; i < sizeof(text); i++)
        text[i] = (char)('a' + (i * 7 + (size_t)ctx->id) % 26);

    char dpath[512], tmpname[64], dstname[64], dents[4096], rbuf[512];
    unsigned iter = 0;

    while (now_mono() < ctx->deadline) {
        int d = (int)((iter + (unsigned)ctx->id * 11U) & 63U);
        snprintf(dpath, sizeof(dpath), "%s/d%d", ctx->root, d);
        int dfd = open(dpath, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (dfd < 0)
            break;

        /* Directory scan via raw getdents64 + statx + readlinkat. */
        while (syscall(SYS_getdents64, dfd, dents, sizeof(dents)) > 0) {
        }
        for (int f = 0; f < 16; f++) {
            char fn[32];
            struct statx stx;
            snprintf(fn, sizeof(fn), "f%d.c", (f + (int)iter) & 63);
            statx(dfd, fn, AT_SYMLINK_NOFOLLOW,
                  STATX_BASIC_STATS | STATX_BTIME, &stx);
        }
        (void)readlinkat(dfd, "latest.sym", rbuf, sizeof(rbuf));

        /* Atomic write + xattr + fallocate + renameat2, then copy_file_range. */
        snprintf(tmpname, sizeof(tmpname), ".tmp-%d-%u", ctx->id, iter & 15U);
        snprintf(dstname, sizeof(dstname), "work-%d-%u.c", ctx->id, iter & 7U);
        int wfd = openat(dfd, tmpname, O_CREAT | O_RDWR | O_TRUNC | O_CLOEXEC, 0644);
        if (wfd >= 0) {
            (void)fallocate(wfd, 0, 0, sizeof(text));
            if (write(wfd, text, sizeof(text)) > 0) {
                (void)fsetxattr(wfd, "user.prf", "autofdo", 7, 0);
                char xval[16];
                (void)fgetxattr(wfd, "user.prf", xval, sizeof(xval));
                if ((iter & 7U) == 0)
                    fdatasync(wfd);
            }
            int cfd = openat(dfd, "copy.tmp",
                             O_CREAT | O_WRONLY | O_TRUNC | O_CLOEXEC, 0644);
            if (cfd >= 0) {
                loff_t in_off = 0, out_off = 0;
                (void)copy_file_range(wfd, &in_off, cfd, &out_off, 1024, 0);
                close(cfd);
                unlinkat(dfd, "copy.tmp", 0);
            }
            close(wfd);
            (void)syscall(SYS_renameat2, dfd, tmpname, dfd, dstname, 0);
        }

        /* POSIX byte-range lock + BSD flock contention on the shared lockfile. */
        struct flock fl = {
            .l_type = (iter & 3U) ? F_RDLCK : F_WRLCK,
            .l_whence = SEEK_SET,
            .l_start = (off_t)((iter & 7U) * 64),
            .l_len = 64,
        };
        if (fcntl(ctx->lock_fd, F_SETLK, &fl) == 0) {
            fl.l_type = F_UNLCK;
            fcntl(ctx->lock_fd, F_SETLK, &fl);
        }
        if ((iter & 3U) == 0 && flock(ctx->lock_fd, LOCK_SH | LOCK_NB) == 0)
            flock(ctx->lock_fd, LOCK_UN);

        close(dfd);
        iter++;
    }
    return NULL;
}

static int run_vfs(double seconds, const char *root) {
    char line[1024];
    int len = snprintf(line, sizeof(line),
                       "#include <stdint.h>\nint prf_fn(int x) { return x * 3 + 7; }\n");
    char sub[512], fpath[576];
    for (int d = 0; d < 64; d++) {
        snprintf(sub, sizeof(sub), "%s/d%d", root, d);
        mkdir(sub, 0755);
        for (int f = 0; f < 64; f++) {
            snprintf(fpath, sizeof(fpath), "%s/f%d.c", sub, f);
            int fd = open(fpath, O_CREAT | O_WRONLY | O_TRUNC | O_CLOEXEC, 0644);
            if (fd >= 0) {
                for (int r = 0; r < 16; r++) {
                    if (write(fd, line, (size_t)len) < 0)
                        break;
                }
                close(fd);
            }
        }
        snprintf(fpath, sizeof(fpath), "%s/latest.sym", sub);
        (void)symlink("f0.c", fpath);
    }

    snprintf(fpath, sizeof(fpath), "%s/.lock", root);
    int lfd = open(fpath, O_CREAT | O_RDWR | O_CLOEXEC, 0644);
    if (lfd < 0)
        return 1;
    (void)ftruncate(lfd, 4096);

    int nth = clamp_threads(8);
    pthread_t wth, th[8];
    struct vfs_ctx wctx = { .deadline = now_mono() + seconds, .root = root, .lock_fd = lfd };
    struct vfs_ctx ctx[8];
    pthread_create(&wth, NULL, inotify_drainer, &wctx);
    for (int i = 0; i < nth; i++) {
        ctx[i] = (struct vfs_ctx){
            .deadline = wctx.deadline, .root = root, .lock_fd = lfd, .id = i, .nth = nth
        };
        pthread_create(&th[i], NULL, vfs_worker, &ctx[i]);
    }
    for (int i = 0; i < nth; i++)
        pthread_join(th[i], NULL);
    pthread_join(wth, NULL);
    close(lfd);
    return 0;
}

/* ---- net: IPPROTO_MPTCP + SO_ATTACH_FILTER BPF JIT + sendmmsg/recvmmsg -- */

struct net_ctx {
    double deadline;
    uint16_t port;
};

static void *mptcp_server(void *arg) {
    int lfd = *(int *)arg;
    char buf[16384];
    for (;;) {
        int cfd = accept4(lfd, NULL, NULL, SOCK_CLOEXEC);
        if (cfd < 0)
            break;
        while (recv(cfd, buf, sizeof(buf), 0) > 0) {
        }
        close(cfd);
    }
    return NULL;
}

static void *mptcp_runner(void *arg) {
    double dl = *(double *)arg;
    int lfd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, IPPROTO_MPTCP);
    if (lfd < 0)
        return NULL;
    int one = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in sin = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = 0,
    };
    socklen_t slen = sizeof(sin);
    if (bind(lfd, (struct sockaddr *)&sin, slen) != 0 ||
        listen(lfd, 8) != 0 ||
        getsockname(lfd, (struct sockaddr *)&sin, &slen) != 0) {
        close(lfd);
        return NULL;
    }

    pthread_t srv;
    pthread_create(&srv, NULL, mptcp_server, &lfd);

    char payload[16384];
    memset(payload, 'm', sizeof(payload));
    while (now_mono() < dl) {
        int cfd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, IPPROTO_MPTCP);
        if (cfd < 0)
            break;
        if (connect(cfd, (struct sockaddr *)&sin, sizeof(sin)) == 0) {
            for (int i = 0; i < 64 && now_mono() < dl; i++) {
                if (send(cfd, payload, sizeof(payload), MSG_NOSIGNAL) <= 0)
                    break;
            }
        }
        close(cfd);
    }
    shutdown(lfd, SHUT_RDWR);
    close(lfd);
    pthread_join(srv, NULL);
    return NULL;
}

static void *udp_bpf_mmsg(void *arg) {
    double dl = *(double *)arg;
    int rfd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    int sfd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (rfd < 0 || sfd < 0) {
        if (rfd >= 0) close(rfd);
        if (sfd >= 0) close(sfd);
        return NULL;
    }

    /* Unprivileged cBPF filter: kernel migrates and JIT-compiles it to eBPF. */
    struct sock_filter insns[] = {
        BPF_STMT(BPF_LD | BPF_W | BPF_LEN, 0),
        BPF_JUMP(BPF_JMP | BPF_JGE | BPF_K, 64, 0, 1),
        BPF_STMT(BPF_RET | BPF_K, 0x40000),
        BPF_STMT(BPF_RET | BPF_K, 0),
    };
    struct sock_fprog prog = { .len = 4, .filter = insns };
    (void)setsockopt(rfd, SOL_SOCKET, SO_ATTACH_FILTER, &prog, sizeof(prog));

    struct sockaddr_in sin = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = 0,
    };
    socklen_t slen = sizeof(sin);
    if (bind(rfd, (struct sockaddr *)&sin, slen) != 0 ||
        getsockname(rfd, (struct sockaddr *)&sin, &slen) != 0 ||
        connect(sfd, (struct sockaddr *)&sin, slen) != 0) {
        close(rfd);
        close(sfd);
        return NULL;
    }

    enum { BATCH = 32, PKTSZ = 256 };
    char sbuf[BATCH][PKTSZ], rbuf[BATCH][PKTSZ];
    struct iovec siov[BATCH], riov[BATCH];
    struct mmsghdr smsg[BATCH], rmsg[BATCH];
    memset(sbuf, 'q', sizeof(sbuf));
    memset(smsg, 0, sizeof(smsg));
    memset(rmsg, 0, sizeof(rmsg));
    for (int i = 0; i < BATCH; i++) {
        siov[i] = (struct iovec){ .iov_base = sbuf[i], .iov_len = PKTSZ };
        riov[i] = (struct iovec){ .iov_base = rbuf[i], .iov_len = PKTSZ };
        smsg[i].msg_hdr.msg_iov = &siov[i];
        smsg[i].msg_hdr.msg_iovlen = 1;
        rmsg[i].msg_hdr.msg_iov = &riov[i];
        rmsg[i].msg_hdr.msg_iovlen = 1;
    }

    while (now_mono() < dl) {
        (void)sendmmsg(sfd, smsg, BATCH, 0);
        (void)recvmmsg(rfd, rmsg, BATCH, MSG_DONTWAIT, NULL);
    }

    close(rfd);
    close(sfd);
    return NULL;
}

static int run_net(double seconds) {
    double dl = now_mono() + seconds;
    pthread_t mt, ut[2];
    pthread_create(&mt, NULL, mptcp_runner, &dl);
    pthread_create(&ut[0], NULL, udp_bpf_mmsg, &dl);
    pthread_create(&ut[1], NULL, udp_bpf_mmsg, &dl);
    pthread_join(mt, NULL);
    pthread_join(ut[0], NULL);
    pthread_join(ut[1], NULL);
    return 0;
}

/* ---- sandbox: clone3(CLONE_PIDFD) + waitid + Landlock + seccomp-BPF ----- */

static void child_sandbox_run(void) {
    (void)syscall(__NR_close_range, 3U, ~0U, 0U);
    (void)prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);

    struct landlock_ruleset_attr attr = {
        .handled_access_fs = LANDLOCK_ACCESS_FS_READ_FILE |
                             LANDLOCK_ACCESS_FS_READ_DIR |
                             LANDLOCK_ACCESS_FS_EXECUTE,
    };
    int rfd = (int)syscall(__NR_landlock_create_ruleset, &attr, sizeof(attr), 0);
    if (rfd >= 0) {
        const char *allow[] = { "/tmp", "/var/tmp", "/usr", "/etc" };
        for (size_t i = 0; i < 4; i++) {
            int pfd = open(allow[i], O_PATH | O_CLOEXEC);
            if (pfd >= 0) {
                struct landlock_path_beneath_attr pb = {
                    .allowed_access = attr.handled_access_fs,
                    .parent_fd = pfd,
                };
                (void)syscall(__NR_landlock_add_rule, rfd,
                              LANDLOCK_RULE_PATH_BENEATH, &pb, 0);
                close(pfd);
            }
        }
        (void)syscall(__NR_landlock_restrict_self, rfd, 0);
        close(rfd);
    }

    /* Permissive seccomp-BPF filter that exercises __seccomp_filter + cache. */
    struct sock_filter sf[] = {
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, __NR_ptrace, 0, 1),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | (EPERM & SECCOMP_RET_DATA)),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
    };
    struct sock_fprog sp = { .len = 4, .filter = sf };
    (void)prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &sp);

    struct statx stx;
    char buf[128];
    for (int i = 0; i < 8; i++) {
        statx(AT_FDCWD, "/var/tmp", 0, STATX_BASIC_STATS, &stx);
        int fd = open("/etc/os-release", O_RDONLY | O_CLOEXEC);
        if (fd >= 0) {
            (void)read(fd, buf, sizeof(buf));
            close(fd);
        }
    }
    _exit(0);
}

static void *sandbox_worker(void *arg) {
    double dl = *(double *)arg;
    int ep = epoll_create1(EPOLL_CLOEXEC);
    while (now_mono() < dl) {
        int pidfd = -1;
        struct clone_args ca;
        memset(&ca, 0, sizeof(ca));
        ca.flags = CLONE_PIDFD;
        ca.pidfd = (uintptr_t)&pidfd;
        ca.exit_signal = SIGCHLD;

        long pid = syscall(SYS_clone3, &ca, sizeof(ca));
        if (pid == 0) {
            child_sandbox_run();
        } else if (pid > 0 && pidfd >= 0) {
            if (ep >= 0) {
                struct epoll_event ev = { .events = EPOLLIN, .data.fd = pidfd };
                if (epoll_ctl(ep, EPOLL_CTL_ADD, pidfd, &ev) == 0) {
                    struct epoll_event out;
                    epoll_wait(ep, &out, 1, 100);
                    epoll_ctl(ep, EPOLL_CTL_DEL, pidfd, NULL);
                }
            }
            siginfo_t inf;
            memset(&inf, 0, sizeof(inf));
            waitid(P_PIDFD, (id_t)pidfd, &inf, WEXITED);
            close(pidfd);
        } else if (pid > 0) {
            waitpid((pid_t)pid, NULL, 0);
        } else {
            break;
        }
    }
    if (ep >= 0)
        close(ep);
    return NULL;
}

static int run_sandbox(double seconds) {
    double dl = now_mono() + seconds;
    int nth = clamp_threads(4);
    pthread_t th[4];
    for (int i = 0; i < nth; i++)
        pthread_create(&th[i], NULL, sandbox_worker, &dl);
    for (int i = 0; i < nth; i++)
        pthread_join(th[i], NULL);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s <vm|ipc|uring|vfs|net|sandbox> <seconds> [dir]\n", argv[0]);
        return 2;
    }
    signal(SIGPIPE, SIG_IGN);
    const char *mode = argv[1];
    double seconds = atof(argv[2]);
    if (seconds <= 0.0)
        seconds = 1.0;

    if (strcmp(mode, "vm") == 0)
        return run_vm(seconds);
    if (strcmp(mode, "ipc") == 0)
        return run_ipc(seconds);
    if (strcmp(mode, "uring") == 0)
        return argc >= 4 ? run_uring(seconds, argv[3]) : 2;
    if (strcmp(mode, "vfs") == 0)
        return argc >= 4 ? run_vfs(seconds, argv[3]) : 2;
    if (strcmp(mode, "net") == 0)
        return run_net(seconds);
    if (strcmp(mode, "sandbox") == 0)
        return run_sandbox(seconds);

    fprintf(stderr, "unknown mode: %s\n", mode);
    return 2;
}
