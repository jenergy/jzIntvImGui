// stdout and stderr on Android (TODO 11, 2026-11-13). jzintv writes its messages with jzp_printf (stdout) and
// fprintf(stderr, ...), the app with std::cout: on Android they went nowhere, so an "Emulation error" or a jzintv that
// quit the app showed no reason. Here they go to logcat, tag "jzintv" (stdout INFO, stderr WARN), line by line, from a
// thread that reads two pipes. jzintv still calls exit() on some fatal errors: an atexit handler writes what is left in
// the pipes before the process ends, so the last message (the reason) reaches logcat.
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <unistd.h>

#include <android/log.h>
#include <string>

// 3.0.1 (on Android a bad cfg file stopped the game with no explanation): every line also goes to a file in the
// folder of the app (android_stdio_log_file(), made again at every
// start of the app), and the stderr lines written between android_stdio_capture(true) and (false) are also kept: the
// app shows them in its popup when a game can't start (the reason, e.g. a wrong line of a hackfile).
static FILE *log_file = nullptr;
static std::string *capture_target = nullptr;

static void log_write(bool is_stderr, const char *line) {
    __android_log_write(is_stderr ? ANDROID_LOG_WARN : ANDROID_LOG_INFO, "jzintv", line);
    if (log_file != nullptr) {
        fputs(line, log_file);
        fputc('\n', log_file);
        fflush(log_file);
    }
    if (is_stderr && capture_target != nullptr) {
        capture_target->append(line).append("\n");
    }
}

namespace {
    struct log_pipe_t {
        int fd = -1; // read end, non-blocking
        bool is_stderr = false;
        char buf[1024];
        size_t len = 0;
    };

    log_pipe_t log_pipes[2];
    pthread_mutex_t log_pipes_mutex = PTHREAD_MUTEX_INITIALIZER;

    // Writes the complete lines of the buffer and keeps the rest; with all (or a full buffer) also the rest.
    // Empty lines are not written.
    void emit_lines(log_pipe_t *p, bool all) {
        size_t start = 0;
        for (size_t i = 0; i < p->len; i++) {
            if (p->buf[i] == '\n') {
                p->buf[i] = 0;
                if (i > start) {
                    log_write(p->is_stderr, p->buf + start);
                }
                start = i + 1;
            }
        }
        if (start < p->len && (all || (start == 0 && p->len == sizeof(p->buf) - 1))) {
            p->buf[p->len] = 0;
            log_write(p->is_stderr, p->buf + start);
            start = p->len;
        }
        memmove(p->buf, p->buf + start, p->len - start);
        p->len -= start;
    }

    // Reads what the pipe has now (the read end is non-blocking: never waits while holding the mutex)
    void drain_pipe(log_pipe_t *p) {
        while (true) {
            ssize_t n = read(p->fd, p->buf + p->len, sizeof(p->buf) - 1 - p->len);
            if (n > 0) {
                p->len += n;
                emit_lines(p, false);
            } else if (n < 0 && errno == EINTR) {
                continue;
            } else {
                return; // nothing now (EAGAIN), or the pipe is closed
            }
        }
    }

    void *log_pipes_reader(void *) {
        struct pollfd fds[2] = {{log_pipes[0].fd, POLLIN, 0}, {log_pipes[1].fd, POLLIN, 0}};
        while (true) {
            if (poll(fds, 2, -1) <= 0) {
                continue; // EINTR
            }
            pthread_mutex_lock(&log_pipes_mutex);
            for (int i = 0; i < 2; i++) {
                if (fds[i].revents) {
                    drain_pipe(&log_pipes[i]);
                }
            }
            pthread_mutex_unlock(&log_pipes_mutex);
        }
        return nullptr;
    }

    // exit(): the stdio buffers are flushed after the atexit handlers, so here first, then the pipes are emptied
    void log_pipes_at_exit() {
        fflush(stdout);
        fflush(stderr);
        pthread_mutex_lock(&log_pipes_mutex);
        for (log_pipe_t &p: log_pipes) {
            drain_pipe(&p);
            emit_lines(&p, true);
        }
        pthread_mutex_unlock(&log_pipes_mutex);
    }
}

// Called once, at the start (init_platform)
void redirect_stdio_to_log() {
    const int std_fds[2] = {STDOUT_FILENO, STDERR_FILENO};
    for (int i = 0; i < 2; i++) {
        int fds[2];
        if (pipe(fds) != 0) {
            return;
        }
        fcntl(fds[0], F_SETFL, fcntl(fds[0], F_GETFL) | O_NONBLOCK);
        dup2(fds[1], std_fds[i]);
        close(fds[1]);
        log_pipes[i].fd = fds[0];
        log_pipes[i].is_stderr = i == 1;
    }
    setvbuf(stdout, nullptr, _IOLBF, 0); // a pipe would make it fully buffered: lines would arrive late
    setvbuf(stderr, nullptr, _IONBF, 0);
    pthread_t thread;
    if (pthread_create(&thread, nullptr, log_pipes_reader, nullptr) == 0) {
        pthread_detach(thread);
    }
    atexit(log_pipes_at_exit);
}

// 3.0.1: the file with all the lines (stdout and stderr of jzintv and of the app), made again at every start of the app.
// Its lines are written by the thread of the pipes, under their mutex.
void android_stdio_log_file(const char *path) {
    pthread_mutex_lock(&log_pipes_mutex);
    if (log_file != nullptr) {
        fclose(log_file);
    }
    log_file = fopen(path, "w");
    pthread_mutex_unlock(&log_pipes_mutex);
}

// 3.0.1: on = the stderr lines from now on are also kept in *captured (emptied first); off = nothing more is kept. Both
// empty the pipes first, so the lines written until now are where they belong: with off they are all in the capture, and
// 3.0.6, with on none of them is (before, a line written just before the capture and not yet read by the thread of the
// pipes was kept too, and shown in the popup of a game that could not start).
void android_stdio_capture(bool on, std::string *captured) {
    fflush(stdout);
    fflush(stderr);
    pthread_mutex_lock(&log_pipes_mutex);
    for (log_pipe_t &p: log_pipes) {
        if (p.fd >= 0) {
            drain_pipe(&p);
        }
    }
    if (on) {
        captured->clear();
        capture_target = captured;
    } else {
        capture_target = nullptr;
    }
    pthread_mutex_unlock(&log_pipes_mutex);
}
