#pragma once
// Same checked literal grammar in the standalone and native joint builds.
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

namespace {
void skip_space(const char*& p) { p += strspn(p, " \t\r\n"); }

bool literal(const char*& p, const char* expected) {
    skip_space(p);
    const auto n = strlen(expected);
    if (strncmp(p, expected, n)) return false;
    p += n;
    return true;
}

bool vector4(const char*& p, const char* name, float (&out)[4]) {
    if (!literal(p, name) || !literal(p, "(")) return false;
    for (int i = 0; i < 4; ++i) {
        if (i && !literal(p, ",")) return false;
        skip_space(p);
        char* end;
        errno = 0;
        out[i] = strtof(p, &end);
        if (errno || end == p || !__builtin_isfinite(out[i])) return false;
        p = end;
        if (*p == 'f' || *p == 'F') ++p;
    }
    return literal(p, ")");
}

bool read_literals(const char* input, float (&kp)[4], float (&kd)[4]) {
    int src = open(input, O_RDONLY | O_CLOEXEC);
    if (src < 0) return false;
    char text[4096];
    // Read to EOF, treating short reads and oversized edits conservatively.
    size_t length = 0;
    while (length < sizeof(text)) {
        ssize_t n = read(src, text + length, sizeof(text) - length);
        if (n < 0) { close(src); return false; }
        if (!n) break;
        length += size_t(n);
    }
    close(src);
    if (!length || length == sizeof(text) || memchr(text, 0, length)) return false;
    text[length] = 0;
    const char* p = text;
    if (!vector4(p, "S10_KP", kp) || !vector4(p, "S10_KD", kd)) return false;
    skip_space(p);
    if (*p) return false;
    return true;
}
}  // namespace
