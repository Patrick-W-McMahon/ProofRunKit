/**
 * @file prk_native_parent_watch.c
 * @brief POSIX only: ends the isolated native fixture runner when direct-parent supervision is lost.
 *
 * The ordinary launcher owns the sole response-pipe reader. Retaining a private close-on-exec duplicate of
 * the write end lets the watcher notice loss of that reader even after a start/reparenting race or if a fixture
 * closes stdout. This is not an outer-suite cancellation mechanism or a hostile-fixture sandbox.
 */
#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "prk_native_internal.h"

#define PRK_NATIVE_PARENT_WATCH_INTERVAL_NS 100000000L

typedef struct PrkNativeParentWatch {
    pid_t parent;
    pid_t self;
    pid_t owned_group_target;
    int response_fd;
} PrkNativeParentWatch;

/* This is initialized exactly once, before any fixture runs; only the detached reader thread observes it thereafter. */
static PrkNativeParentWatch watch;

PrkNativeWatchObservation prk_native_watch_observation(int poll_result, short revents, int parent_same) {
    if (!parent_same) {
        return PRK_NATIVE_WATCH_GONE;
    }
    if (poll_result < 0 || (revents & POLLNVAL) != 0) {
        return PRK_NATIVE_WATCH_UNAVAILABLE;
    }
    if ((revents & (POLLERR | POLLHUP)) != 0) {
        return PRK_NATIVE_WATCH_GONE;
    }
    /* With events=0 there is no other expected event. Do not continue on an unexplained observation. */
    return poll_result == 0 && revents == 0 ? PRK_NATIVE_WATCH_ALIVE : PRK_NATIVE_WATCH_UNAVAILABLE;
}

pid_t prk_native_own_group_target(pid_t self, pid_t group) {
    return self > 1 && self == group ? -self : 0;
}

static PrkNativeWatchObservation prk_observe_native_parent(const PrkNativeParentWatch* state) {
    struct pollfd output = {state->response_fd, 0, 0};
    const int result = poll(&output, 1, 0);
    return prk_native_watch_observation(result, output.revents, getppid() == state->parent);
}

/* A group is signalled only by the explicit original runner PID, not the mutable current process group (kill(0)).
 * A runner that did not originally lead its own group never acquires permission to signal a group. */
static void prk_end_native_runner(const PrkNativeParentWatch* state, int fixture_started) {
    if (fixture_started && state->owned_group_target < -1) {
        (void)kill(state->owned_group_target, SIGKILL);
    }
    if (state->self > 0) {
        (void)kill(state->self, SIGKILL);
    }
    _exit(125); /* Fail closed even if self-signal could not be delivered. */
}

static void* prk_watch_native_parent(void* value) {
    const PrkNativeParentWatch* state = (const PrkNativeParentWatch*)value;
    const struct timespec interval = {0, PRK_NATIVE_PARENT_WATCH_INTERVAL_NS};
    while (prk_observe_native_parent(state) == PRK_NATIVE_WATCH_ALIVE) {
        (void)nanosleep(&interval, NULL);
    }
    /* Any lost or failed supervision is terminal. */
    prk_end_native_runner(state, 1);
    return NULL;
}

int prk_start_native_parent_watch(void) {
    watch.parent = getppid();
    watch.self = getpid();
    watch.owned_group_target = prk_native_own_group_target(watch.self, getpgrp());
    watch.response_fd = -1;
    struct stat info;
    const int flags = fcntl(STDOUT_FILENO, F_GETFL);
    if (watch.parent <= 0 || watch.self <= 0 || flags < 0 || (flags & O_ACCMODE) != O_WRONLY ||
        fstat(STDOUT_FILENO, &info) != 0 || !S_ISFIFO(info.st_mode)) {
        return 0;
    }
    /* POSIX.1-2008; the duplicate must not survive a fixture exec. */
    watch.response_fd = fcntl(STDOUT_FILENO, F_DUPFD_CLOEXEC, 3);
    if (watch.response_fd < 0) {
        return 0;
    }
    const PrkNativeWatchObservation observation = prk_observe_native_parent(&watch);
    if (observation == PRK_NATIVE_WATCH_GONE) {
        /* No fixture has run yet; terminate only this runner. */
        prk_end_native_runner(&watch, 0);
    }
    if (observation != PRK_NATIVE_WATCH_ALIVE) {
        (void)close(watch.response_fd);
        return 0;
    }
    sigset_t all_signals;
    sigset_t previous;
    if (sigfillset(&all_signals) != 0 || pthread_sigmask(SIG_SETMASK, &all_signals, &previous) != 0) {
        (void)close(watch.response_fd);
        return 0;
    }
    pthread_t thread;
    const int started = pthread_create(&thread, NULL, &prk_watch_native_parent, &watch) == 0;
    const int restored = pthread_sigmask(SIG_SETMASK, &previous, NULL) == 0;
    if (!started) {
        (void)close(watch.response_fd);
        return 0;
    }
    /* A started watcher owns its descriptor until process exit. If restoration/detach fails, refuse the fixture. */
    const int detached = pthread_detach(thread) == 0;
    if (!restored || !detached) {
        return 0;
    }
    /* Close the last startup race as far as the ordinary launcher's exclusive reader can prove. */
    if (prk_observe_native_parent(&watch) != PRK_NATIVE_WATCH_ALIVE) {
        prk_end_native_runner(&watch, 0);
    }
    return 1;
}
