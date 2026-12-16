// Bound to the workspace, never receives network requests or starts a node.
// Build a fresh binary record from the two declarations for every request.
#include "s10_gains.h"
#include "sdk_session.h"
#include "gain_literals.hpp"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <new>
#include <pthread.h>
#include <atomic>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/inotify.h>
#include <sys/mman.h>

namespace {
constexpr char input[] = "src/S10_sdk_deploy/run_policy/s10_gains.def";
constexpr char output[] = "install/lib/s10_sdk_deploy/s10_gains.bin";

bool build() {
    s10::Gains g{s10::gain_magic, s10::gain_version, {}, {}, 0};
    if (!read_literals(input, g.kp, g.kd)) return false;
    g.checksum = s10::checksum(g);
    int installed = open(output, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (installed >= 0) {
        unsigned char current[sizeof(g) + 1];
        const auto count = read(installed, current, sizeof(current));
        close(installed);
        if (count == sizeof(g) && !memcmp(current, &g, sizeof(g))) return true;
    }
    char tmp[] = "install/lib/s10_sdk_deploy/.gains.XXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0) return false;
    bool ok = write(fd, &g, sizeof(g)) == sizeof(g) && fchmod(fd, 0644) == 0;
    if (close(fd)) ok = false;
    if (ok && rename(tmp, output) == 0) return true;
    unlink(tmp);
    return false;
}
// SDK-only target. A clean build records the actual GCC dependency sets
// from Ninja. Never skip normal graph evaluation when one of them changed,
// the manifest is missing, or any SDK output has been removed.
struct Directory {
    int fd;
    ~Directory() { if (fd >= 0) close(fd); }
};

// Foreground SDK session on a local Linux filesystem. Arm watches
// before taking each snapshot, then reject a queued event or overflow.
// A changed dependency requires an ordinary fresh graph evaluation.
bool quiet(int fd) {
    if (fd < 0) return true;
    alignas(inotify_event) char events[4096];
    return read(fd, events, sizeof(events)) < 0 && errno == EAGAIN;
}

bool watch(int fd, const char* path, bool directory = false) {
    if (fd < 0) return true;
    const uint32_t mask = IN_ATTRIB | IN_MOVE_SELF | IN_DELETE_SELF |
        (directory ? IN_CREATE | IN_MOVED_TO | IN_MOVED_FROM | IN_DELETE : IN_MODIFY);
    return inotify_add_watch(fd, path, mask | IN_MASK_ADD) >= 0;
}

bool matches(const unsigned char* p, const unsigned char* end, int notify, bool workspace,
             std::atomic<unsigned>* cursor = nullptr) {
    if (end - p < 12 || memcmp(p, workspace ? "S10W" : "S10F", 4)) return false;
    uint32_t count, groups;
    memcpy(&count, p + 4, 4);
    memcpy(&groups, p + 8, 4);
    p += 12;
    if (count == 0 || groups > count) return false;
    // Every worker validates the encoding up to the end. Hand out small
    // ranges of records as workers finish, so slower directory lookups
    // or late thread startup do not leave the other workers idle.
    constexpr unsigned chunk = 32;
    unsigned first = 0, last = cursor ? 0 : count;
    uint32_t index = 0;
    auto path = [&]() -> const char* {
        const char* name = reinterpret_cast<const char*>(p);
        auto* last = static_cast<const unsigned char*>(memchr(p, 0, end - p));
        if (!last || last == p) return nullptr;
        p = last + 1;
        return name;
    };
    for (uint32_t i = 0; i < groups; ++i) {
        if (end - p < 4) return false;
        uint32_t files;
        memcpy(&files, p, 4);
        p += 4;
        if (files == 0 || files > count) return false;
        count -= files;
        const char* parent = path();
        if (!parent) return false;
        Directory dir{-1};
        for (uint32_t j = 0; j < files; ++j) {
            uint64_t record[4];
            if (end - p <= int(sizeof(record))) return false;
            memcpy(record, p, sizeof(record));
            p += sizeof(record);
            const char* name = path();
            struct stat st;
            if (!name) return false;
            const auto pos = index++;
            if (pos == last && cursor) {
                first = cursor->fetch_add(chunk, std::memory_order_relaxed);
                last = first + chunk;
            }
            if (pos < first) continue;
            // A short group saves more by avoiding concurrent updates
            // to the process-wide descriptor table than by sharing an fd.
            if (notify < 0 && files <= 3) {
                char full[4096];
                const size_t prefix = strlen(parent), length = strlen(name);
                if (prefix + length + 2 > sizeof(full)) return false;
                memcpy(full, parent, prefix);
                full[prefix] = '/';
                memcpy(full + prefix + 1, name, length + 1);
                if (stat(full, &st)) return false;
            } else {
                if (dir.fd < 0) {
                    dir.fd = open(parent, O_PATH | O_DIRECTORY | O_CLOEXEC);
                    if (dir.fd < 0) return false;
                }
                if (notify >= 0) {
                    char full[4096];
                    int length = snprintf(full, sizeof(full), "%s/%s", parent, name);
                    if (length < 0 || size_t(length) >= sizeof(full)) return false;
                    if (fstatat(dir.fd, name, &st, 0) || !watch(notify, full, S_ISDIR(st.st_mode))) return false;
                }
                if (fstatat(dir.fd, name, &st, 0) != 0) return false;
            }
            auto ns = [](timespec t) { return uint64_t(t.tv_sec) * 1000000000 + t.tv_nsec; };
            if (st.st_ino != record[0] || uint64_t(st.st_size) != record[1] ||
                ns(st.st_mtim) != record[2] || ns(st.st_ctim) != record[3]) return false;
        }
    }
    return count == 0 && p == end;
}

// A one-shot command checks every file. Only the foreground sessions
// use inotify, with a single reader and a check for pending events.
bool scan(const unsigned char* start, const unsigned char* end, bool workspace) {
    const char* jobs = getenv("CMAKE_BUILD_PARALLEL_LEVEL");
    const long limit = jobs ? strtol(jobs, nullptr, 10) : 1;
    // Native builds cover more than 1,900 workspace records, or about
    // 770 in the SDK alone. Limit thread startup for the smaller list.
    constexpr unsigned workspace_max = 8;
    const unsigned cap = workspace ? workspace_max : 5;
    const unsigned n = limit < 2 ? 1 : (limit < cap ? unsigned(limit) : cap);
    if (n == 1) return matches(start, end, -1, workspace);
    struct Part {
        const unsigned char* start;
        const unsigned char* end;
        bool workspace;
        std::atomic<unsigned>* cursor;
        bool ok;
    };
    auto check = [](void* arg) -> void* {
        auto& r = *static_cast<Part*>(arg);
        r.ok = matches(r.start, r.end, -1, r.workspace, r.cursor);
        return nullptr;
    };
    pthread_t ids[workspace_max];
    Part parts[workspace_max];
    std::atomic<unsigned> cursor{0};
    unsigned launched = 0;
    for (unsigned i = 1; i < n; ++i) {
        parts[i] = {start, end, workspace, &cursor, false};
        if (pthread_create(&ids[i], nullptr, check, &parts[i])) break;
        launched = i;
    }
    // Any workers that started and the caller drain the same queue.
    bool ok = matches(start, end, -1, workspace, &cursor);
    for (unsigned i = 1; i <= launched; ++i) {
        pthread_join(ids[i], nullptr);
        ok = ok && parts[i].ok;
    }
    return ok;
}

bool sdk_current(int notify = -1, bool workspace = false) {
    const char* index = workspace ? "build/s10_sdk_deploy/workspace.inputs"
                                  : "build/s10_sdk_deploy/sdk.inputs";
    if (!watch(notify, index)) return false;
    int fd = open(index, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return false;
    struct stat st;
    if (fstat(fd, &st) || st.st_size <= 0 || st.st_size > 16777216) {
        close(fd);
        return false;
    }
    void* data = mmap(nullptr, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (data == MAP_FAILED) return false;
    auto* start = static_cast<const unsigned char*>(data);
    bool ok = notify < 0 ? scan(start, start + st.st_size, workspace)
                         : matches(start, start + st.st_size, notify, workspace) && quiet(notify);
    munmap(data, st.st_size);
    return ok;
}
}  // namespace

struct S10Session {
    int notify;
    dev_t device;
    ino_t root;
    bool stale;
};

static S10Session* open_session(bool workspace) {
    struct stat st;
    if (stat(".", &st) != 0) return nullptr;
    int fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (fd < 0) return nullptr;
    if (sdk_current(fd, workspace)) {
        auto* session = new (std::nothrow) S10Session{fd, st.st_dev, st.st_ino, false};
        if (session) return session;
    }
    close(fd);
    return nullptr;
}

S10Session* s10_sdk_open() { return open_session(false); }
S10Session* s10_workspace_open() { return open_session(true); }

int s10_sdk_update(S10Session* session) {
    if (!session || session->stale) return S10_STALE;
    struct stat st;
    if (stat(".", &st) || st.st_dev != session->device || st.st_ino != session->root ||
        !quiet(session->notify)) {
        session->stale = true;
        return S10_STALE;
    }
    bool ok = build();
    if (!quiet(session->notify)) {
        session->stale = true;
        return S10_STALE;
    }
    return ok ? S10_OK : S10_ERROR;
}

void s10_sdk_close(S10Session* session) {
    if (session) close(session->notify);
    delete session;
}

int main(int argc, char** argv) {
    const bool workspace = argc == 2 && !strcmp(argv[1], "--workspace-session");
    const bool guarded = workspace || (argc == 2 && !strcmp(argv[1], "--sdk-session"));
    if (guarded || (argc == 2 && !strcmp(argv[1], "--session"))) {
        S10Session* session = guarded ? open_session(workspace) : nullptr;
        if (guarded && !session) {
            fputs("Cannot verify build dependencies. Rebuild the workspace.\n", stderr);
            return 3;
        }
        // One line per edit, one reply after the atomic rename. The caller
        // owns the pipes and closing stdin ends the foreground session.
        setvbuf(stdout, nullptr, _IOLBF, 0);
        puts(workspace ? "S10 WORKSPACE READY" : (guarded ? "S10 SDK READY" : "S10 GAINS READY"));
        char line[64];
        int status = 0;
        while (fgets(line, sizeof(line), stdin)) {
            if (strcmp(line, "build\n")) { status = 2; break; }
            int result = guarded ? s10_sdk_update(session) : (build() ? S10_OK : S10_ERROR);
            if (result == S10_STALE) { puts("STALE"); status = 3; break; }
            puts(result == S10_OK ? "OK" : "ERROR");
        }
        s10_sdk_close(session);
        return ferror(stdin) ? 1 : status;
    }
    if (argc == 3 && !strcmp(argv[1], "--workspace")) {
        if (!sdk_current(-1, true)) {
            // Keep the full Ninja graph authoritative on a miss. Never
            // accept an absent index, a truncated record or changed inputs.
            execlp("ninja", "ninja", "-j", argv[2], "-f", "build/s10_sdk_deploy/s10.ninja",
                   static_cast<char*>(nullptr));
            perror("Cannot start the workspace build");
            return 1;
        }
    } else if (argc == 1) {
        if (!sdk_current()) {
            const char* driver = "src/S10_sdk_deploy/scripts/build_s10.sh";
            execl(driver, driver, static_cast<char*>(nullptr));
            perror("Cannot start the full SDK build");
            return 1;
        }
    } else if (argc != 2 || strcmp(argv[1], "--gains")) {
        return 2;
    }
    if (build()) return 0;
    fputs("Cannot build S10 gains. Check s10_gains.def and install permissions.\n", stderr);
    return 1;
}
