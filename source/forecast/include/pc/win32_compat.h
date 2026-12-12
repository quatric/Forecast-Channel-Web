/**
 * Windows / MinGW-w64 compatibility for the native PC build.
 *
 * This is only included by include/pc/compat.h, which is force-included in
 * front of every translation unit, and only when the host compiler is MinGW.
 * It supplies the small POSIX surface the Linux port uses (mmap, pread/pwrite,
 * readlink, timegm, ...) on top of the Win32 API.
 *
 * The header is deliberately plain C: a few decompiled SDK sources are still
 * compiled as C (src/revolution/TMCC_JPEG).
 */

#ifndef PC_WIN32_COMPAT_H
#define PC_WIN32_COMPAT_H

#ifndef _WIN32
#error "pc/win32_compat.h is for the MinGW build"
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

/* time.h only declares localtime_r/gmtime_r when the POSIX thread-safe
 * functions are requested; several backend files call them. */
#ifndef _POSIX_THREAD_SAFE_FUNCTIONS
#define _POSIX_THREAD_SAFE_FUNCTIONS 200112L
#endif

#include <windows.h>

#include <sys/types.h>

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <fcntl.h>
#include <io.h>
#include <direct.h>
#include <malloc.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef O_BINARY
#define O_BINARY _O_BINARY
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC O_BINARY
#endif
#ifndef O_DIRECTORY
#define O_DIRECTORY 0
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0
#endif
#ifndef F_GETFL
#define F_GETFL 3
#endif
#ifndef F_SETFL
#define F_SETFL 4
#endif
#ifndef F_GETFD
#define F_GETFD 1
#endif
#ifndef F_SETFD
#define F_SETFD 2
#endif
#ifndef FD_CLOEXEC
#define FD_CLOEXEC 1
#endif
#ifndef WNOHANG
#define WNOHANG 1
#endif
#ifndef SIGPIPE
#define SIGPIPE 13
#endif
#ifndef SIGTERM
#define SIGTERM 15
#endif
#ifndef FIONREAD
#define FIONREAD 0x541B
#endif
#ifndef MAP_FAILED
#define MAP_FAILED ((void*)-1)
#endif
#ifndef _SC_NPROCESSORS_ONLN
#define _SC_NPROCESSORS_ONLN 84
#endif
#ifndef EDQUOT
#define EDQUOT 122 /* the Linux value; MinGW has no EDQUOT */
#endif
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

/* MinGW's mkdir() takes one argument; the port calls the POSIX two-argument
 * form. Everything created through it is binary, and O_CLOEXEC is mapped to
 * O_BINARY because every open() in the backend opens a data file. */
#undef mkdir
#define mkdir(path, mode) _mkdir(path)

/* windows.h defines these as empty 16-bit legacy keywords, which collides with
 * the many `near`/`far` parameter names in the decompiled code. */
#ifdef near
#undef near
#endif
#ifdef far
#undef far
#endif

/* MinGW has stat() only (no symlinks to distinguish). */
#ifndef lstat
#define lstat(path, st) stat((path), (st))
#endif

/* not in the MinGW CRT */
#ifndef fchmod
#define fchmod(fd, mode) 0
#endif

/* POSIX names for the deprecated CRT spellings used by some sources. */
#ifndef _CRT_DECLARE_NONSTDC_NAMES
#define _CRT_DECLARE_NONSTDC_NAMES 1
#endif

static inline ssize_t pcwin_pread(int fd, void* dst, size_t count, off_t offset) {
    HANDLE file = (HANDLE)_get_osfhandle(fd);
    if (file == INVALID_HANDLE_VALUE) {
        errno = EBADF;
        return -1;
    }
    OVERLAPPED ov;
    memset(&ov, 0, sizeof(ov));
    {
        LARGE_INTEGER off;
        off.QuadPart = (LONGLONG)offset;
        ov.Offset = off.LowPart;
        ov.OffsetHigh = off.HighPart;
    }
    {
        DWORD got = 0;
        /* A synchronous handle with an explicit OVERLAPPED offset reads at
         * that offset without moving the file pointer, and is safe across
         * threads. */
        if (!ReadFile(file, dst, (DWORD)count, &got, &ov)) {
            DWORD error = GetLastError();
            if (error == ERROR_HANDLE_EOF) {
                return 0;
            }
            errno = error == ERROR_ACCESS_DENIED ? EACCES : EIO;
            return -1;
        }
        return (ssize_t)got;
    }
}

static inline ssize_t pcwin_pwrite(int fd, const void* src, size_t count, off_t offset) {
    HANDLE file = (HANDLE)_get_osfhandle(fd);
    if (file == INVALID_HANDLE_VALUE) {
        errno = EBADF;
        return -1;
    }
    OVERLAPPED ov;
    memset(&ov, 0, sizeof(ov));
    {
        LARGE_INTEGER off;
        off.QuadPart = (LONGLONG)offset;
        ov.Offset = off.LowPart;
        ov.OffsetHigh = off.HighPart;
    }
    {
        DWORD put = 0;
        if (!WriteFile(file, src, (DWORD)count, &put, &ov)) {
            errno = EIO;
            return -1;
        }
        return (ssize_t)put;
    }
}

static inline ssize_t pcwin_readlink(const char* path, char* buf, size_t size) {
    char module[1024];
    DWORD n;
    DWORD i;
    if (strcmp(path, "/proc/self/exe") != 0) {
        errno = ENOENT;
        return -1;
    }
    n = GetModuleFileNameA(NULL, module, (DWORD)sizeof(module));
    if (n == 0 || n >= sizeof(module)) {
        errno = ENOENT;
        return -1;
    }
    for (i = 0; i < n; i++) {
        if (module[i] == '\\') {
            module[i] = '/';
        }
    }
    if (size <= n) {
        errno = ERANGE;
        return -1;
    }
    memcpy(buf, module, n);
    buf[n] = '\0';
    return (ssize_t)n;
}

static inline time_t pcwin_timegm(struct tm* tm) {
    return _mkgmtime(tm);
}

static inline long pcwin_sysconf(int name) {
    if (name == _SC_NPROCESSORS_ONLN) {
        SYSTEM_INFO info;
        GetSystemInfo(&info);
        return (long)(info.dwNumberOfProcessors > 0 ? info.dwNumberOfProcessors : 1);
    }
    return -1;
}

static inline int pcwin_sched_yield(void) {
    SwitchToThread();
    return 0;
}

static inline int pcwin_pthread_cond_clockwait(pthread_cond_t* cond, pthread_mutex_t* mutex, clockid_t clock,
                                               const struct timespec* deadline) {
    /* winpthreads' pthread_cond_timedwait is relative to CLOCK_REALTIME. */
    if (clock == CLOCK_MONOTONIC) {
        struct timespec mono, real;
        struct timespec converted;
        time_t secs;
        long nsecs;
        clock_gettime(CLOCK_MONOTONIC, &mono);
        clock_gettime(CLOCK_REALTIME, &real);
        secs = deadline->tv_sec - mono.tv_sec;
        nsecs = deadline->tv_nsec - mono.tv_nsec;
        if (nsecs < 0) {
            secs--;
            nsecs += 1000000000L;
        }
        converted.tv_sec = real.tv_sec + secs;
        converted.tv_nsec = real.tv_nsec + nsecs;
        if (converted.tv_nsec >= 1000000000L) {
            converted.tv_nsec -= 1000000000L;
            converted.tv_sec++;
        }
        return pthread_cond_timedwait(cond, mutex, &converted);
    }
    return pthread_cond_timedwait(cond, mutex, deadline);
}

/* posix_memalign() is not in the CRT. The memory is released with
 * _aligned_free(); the few allocators that use it do so under _WIN32. */
static inline int pcwin_posix_memalign(void** memptr, size_t alignment, size_t size) {
    void* p = _aligned_malloc(size != 0 ? size : 1, alignment);
    if (p == NULL) {
        *memptr = NULL;
        return ENOMEM;
    }
    *memptr = p;
    return 0;
}

/* mincore(): is the page at `addr` backed by memory? The DSP code uses it to
 * reject accelerator addresses that are not mapped here. */
static inline int pcwin_mincore(void* addr, size_t length, unsigned char* vec) {
    MEMORY_BASIC_INFORMATION info;
    size_t pages = (length + 4095) / 4096;
    size_t i;
    if (VirtualQuery(addr, &info, sizeof(info)) == 0 || info.State != MEM_COMMIT) {
        errno = ENOMEM;
        return -1;
    }
    for (i = 0; i < pages; i++) {
        vec[i] = 1;
    }
    return 0;
}

/* The audio helper process (a POSIX pipe to pacat/pw-cat) is not used on
 * Windows: SDL always has WASAPI. These stubs keep the helper code compiling
 * and make StartHelper() fail cleanly if it were ever called. */
static inline int pcwin_pipe(int fds[2]) {
    fds[0] = -1;
    fds[1] = -1;
    errno = ENOSYS;
    return -1;
}
static inline pid_t pcwin_fork(void) {
    errno = ENOSYS;
    return -1;
}
static inline int pcwin_waitpid(pid_t pid, int* status, int options) {
    (void)pid;
    (void)status;
    (void)options;
    errno = ENOSYS;
    return -1;
}
static inline int pcwin_fcntl(int fd, int cmd, ...) {
    (void)fd;
    (void)cmd;
    errno = ENOSYS;
    return -1;
}
static inline int pcwin_kill(pid_t pid, int sig) {
    (void)pid;
    (void)sig;
    return 0;
}
static inline int pcwin_ioctl(int fd, unsigned long request, ...) {
    (void)fd;
    (void)request;
    errno = ENOSYS;
    return -1;
}
static inline int pcwin_execl(const char* path, const char* arg, ...) {
    (void)path;
    (void)arg;
    errno = ENOSYS;
    return -1;
}
static inline int pcwin_execvp(const char* file, char* const argv[]) {
    (void)file;
    (void)argv;
    errno = ENOSYS;
    return -1;
}

#ifndef pread
#define pread pcwin_pread
#endif
#ifndef pwrite
#define pwrite pcwin_pwrite
#endif
#ifndef readlink
#define readlink pcwin_readlink
#endif
#ifndef timegm
#define timegm pcwin_timegm
#endif
#ifndef sysconf
#define sysconf pcwin_sysconf
#endif
#ifndef sched_yield
#define sched_yield pcwin_sched_yield
#endif
#ifndef pthread_cond_clockwait
#define pthread_cond_clockwait pcwin_pthread_cond_clockwait
#endif
#ifndef posix_memalign
#define posix_memalign pcwin_posix_memalign
#endif
#ifndef mincore
#define mincore pcwin_mincore
#endif
#ifndef pipe
#define pipe pcwin_pipe
#endif
#ifndef fork
#define fork pcwin_fork
#endif
#ifndef waitpid
#define waitpid pcwin_waitpid
#endif
#ifndef fcntl
#define fcntl pcwin_fcntl
#endif
#ifndef kill
#define kill pcwin_kill
#endif
#ifndef execl
#define execl pcwin_execl
#endif
#ifndef execvp
#define execvp pcwin_execvp
#endif

/* ioctl is used as a struct member name in revolution/private/iosrestypes.h,
 * so it must not be an object-like macro. The audio helper uses pcwin_ioctl
 * directly under _WIN32 (see src/pc/audio/audio_out.cpp). */

#endif /* PC_WIN32_COMPAT_H */
