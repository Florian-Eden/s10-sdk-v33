// Generate the two native float arrays from the developer's source edit.
#include "gain_literals.hpp"
#include <stdio.h>

#ifdef S10_USE_LIBELF
#include <gelf.h>
#include <sys/stat.h>

namespace {
// Inspect a fresh image from the native link step. The only variable data
// are two disjoint, read-only arrays initialized to zero by s10_gains.cpp.
bool layout(Elf* elf, const char* image, size_t size, size_t (&offset)[2]) {
    GElf_Ehdr eh;
    size_t names;
    if (!gelf_getehdr(elf, &eh) || eh.e_ident[EI_CLASS] != ELFCLASS64 ||
        eh.e_ident[EI_DATA] != ELFDATA2LSB || eh.e_machine != EM_X86_64 ||
        (eh.e_type != ET_EXEC && eh.e_type != ET_DYN) ||
        elf_getshdrstrndx(elf, &names)) return false;
    const char empty[16] = {};
    for (Elf_Scn* sec = elf_nextscn(elf, nullptr); sec; sec = elf_nextscn(elf, sec)) {
        GElf_Shdr sh;
        if (!gelf_getshdr(sec, &sh)) return false;
        const char* name = elf_strptr(elf, names, sh.sh_name);
        if (!name) return false;
        int slot = !strcmp(name, ".s10_kp") ? 0 : !strcmp(name, ".s10_kd") ? 1 : -1;
        if (slot < 0) continue;
        if (offset[slot] || sh.sh_type != SHT_PROGBITS || sh.sh_flags != SHF_ALLOC ||
            sh.sh_size != sizeof(empty) || sh.sh_offset < sizeof(eh) ||
            sh.sh_offset > size - sizeof(empty) ||
            memcmp(image + sh.sh_offset, empty, sizeof(empty))) return false;
        offset[slot] = sh.sh_offset;
    }
    return offset[0] && offset[1] &&
           (offset[1] >= offset[0] + 16 || offset[0] >= offset[1] + 16);
}

bool publish(const char* output, const char* image, size_t size, mode_t mode) {
    char tmp[] = "rl_deploy.XXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0) return false;
    while (size) {
        ssize_t n = write(fd, image, size);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        image += n;
        size -= size_t(n);
    }
    const bool complete = !size && fchmod(fd, mode & 0777) == 0;
    if (close(fd) == 0 && complete && rename(tmp, output) == 0) return true;
    unlink(tmp);
    return false;
}

bool build(const char* path, const char* output, const float (&kp)[4], const float (&kd)[4]) {
    struct stat st;
    if (elf_version(EV_CURRENT) == EV_NONE) return false;
    FILE* file = fopen(path, "rb");
    if (!file) return false;
    if (fstat(fileno(file), &st) || !S_ISREG(st.st_mode) || st.st_size < off_t(sizeof(GElf_Ehdr))) {
        fclose(file);
        return false;
    }
    size_t size = size_t(st.st_size);
    char* image = static_cast<char*>(malloc(size));
    bool ok = image && fread(image, 1, size, file) == size;
    fclose(file);
    if (ok) {
        size_t offset[2] = {};
        Elf* elf = elf_memory(image, size);
        ok = elf && layout(elf, image, size, offset);
        if (elf) elf_end(elf);
        if (ok) {
            memcpy(image + offset[0], kp, sizeof(kp));
            memcpy(image + offset[1], kd, sizeof(kd));
            ok = publish(output, image, size, st.st_mode);
        }
    }
    free(image);
    return ok;
}
}
#else
namespace {
bool emit(const char* path, const float (&values)[4]) {
    const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) return false;
    const ssize_t n = write(fd, values, sizeof(values));
    return close(fd) == 0 && n == sizeof(values);
}
}

#endif

int main(int argc, char** argv) {
    static_assert(sizeof(float) == 4);
    float kp[4], kd[4];
    if (argc < 2 || !read_literals(argv[1], kp, kd)) {
        fputs("Expected four finite values in each of S10_KP and S10_KD.\n", stderr);
        return 1;
    }
#ifdef S10_USE_LIBELF
    if (argc == 4 && build(argv[2], argv[3], kp, kd)) return 0;
    fputs("Cannot build rl_deploy with the linked gain sections.\n", stderr);
#else
    if (argc == 2 && emit("kp.bin", kp) && emit("kd.bin", kd)) return 0;
    perror("Cannot write S10 gain arrays");
#endif
    return 1;
}
