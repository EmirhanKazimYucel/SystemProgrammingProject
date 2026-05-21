#define _POSIX_C_SOURCE 200809L

#include "tarsau.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef O_BINARY
#define O_BINARY 0
#endif

static int read_file_into_memory(const char *path, unsigned char **buffer_out, size_t *size_out, mode_t *mode_out);

#ifdef _WIN32
static int tarsau_mkdir_compat(const char *path, mode_t mode) {
    (void)mode;
    return mkdir(path);
}
#else
static int tarsau_mkdir_compat(const char *path, mode_t mode) {
    return mkdir(path, mode);
}
#endif

void tarsau_print_usage(void) {
    fprintf(stderr,
            "Kullanim:\n"
            "  tarsau -b dosya1 dosya2 ... [-o arsiv.sau]\n"
            "  tarsau -a arsiv.sau [cikis_dizini]\n");
}

void tarsau_print_error(const char *message) {
    fprintf(stderr, "%s\n", message);
}

bool tarsau_has_sau_extension(const char *path) {
    if (path == NULL) {
        return false;
    }

    const char *dot = strrchr(path, '.');
    return dot != NULL && strcmp(dot, ".sau") == 0;
}

char *tarsau_path_basename(const char *path) {
    if (path == NULL || *path == '\0') {
        return NULL;
    }

    const char *slash = strrchr(path, '/');
    const char *backslash = strrchr(path, '\\');
    if (backslash != NULL && (slash == NULL || backslash > slash)) {
        slash = backslash;
    }

    const char *base = slash != NULL ? slash + 1 : path;
    return tarsau_strdup(base);
}

char *tarsau_strdup(const char *text) {
    if (text == NULL) {
        return NULL;
    }

    size_t length = strlen(text) + 1;
    char *copy = malloc(length);
    if (copy == NULL) {
        return NULL;
    }

    memcpy(copy, text, length);
    return copy;
}

static bool is_regular_ascii_text_file(const char *path, unsigned char **buffer_out, size_t *size_out, mode_t *mode_out) {
    return read_file_into_memory(path, buffer_out, size_out, mode_out) == 0;
}

int tarsau_collect_input_files(int argc,
                              char **argv,
                              TarSauInputFile *files,
                              size_t *file_count,
                              char **archive_path_out) {
    size_t count = 0;
    bool output_seen = false;
    char *archive_path = NULL;

    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "-o") == 0) {
            if (output_seen || i + 1 >= argc) {
                free(archive_path);
                tarsau_print_usage();
                return -1;
            }

            archive_path = tarsau_strdup(argv[++i]);
            if (archive_path == NULL) {
                tarsau_print_error("Bellek ayrilmasi basarisiz oldu!");
                return -1;
            }

            output_seen = true;
            continue;
        }

        if (count >= TARSAU_MAX_INPUT_FILES) {
            free(archive_path);
            tarsau_print_error("En fazla 32 giris dosyasi kabul edilir!");
            return -1;
        }

        unsigned char *buffer = NULL;
        size_t size = 0;
        mode_t mode = 0;

        if (!is_regular_ascii_text_file(argv[i], &buffer, &size, &mode)) {
            char *base = tarsau_path_basename(argv[i]);
            if (base != NULL) {
                fprintf(stderr, "%s giris dosyasinin formati uyumsuzdur!\n", base);
                free(base);
            } else {
                tarsau_print_error("Giris dosyasinin formati uyumsuzdur!");
            }
            free(archive_path);
            return -1;
        }

        char *base = tarsau_path_basename(argv[i]);
        if (base == NULL) {
            free(buffer);
            free(archive_path);
            tarsau_print_error("Dosya adi alinamadi!");
            return -1;
        }

        files[count].name = base;
        files[count].path = tarsau_strdup(argv[i]);
        files[count].size = size;
        files[count].mode = mode;
        files[count].data = buffer;
        ++count;
    }

    uint64_t total_size = 0;
    for (size_t i = 0; i < count; ++i) {
        total_size += files[i].size;
    }

    if (total_size > TARSAU_MAX_ARCHIVE_SIZE) {
        free(archive_path);
        tarsau_print_error("Giris dosyalarinin toplam boyutu 200 MB'i gecemez!");
        tarsau_free_input_files(files, count);
        return -1;
    }

    *file_count = count;
    *archive_path_out = archive_path;
    return 0;
}

void tarsau_free_input_files(TarSauInputFile *files, size_t file_count) {
    if (files == NULL) {
        return;
    }

    for (size_t i = 0; i < file_count; ++i) {
        free(files[i].name);
        free(files[i].path);
        free(files[i].data);
        files[i].name = NULL;
        files[i].path = NULL;
        files[i].data = NULL;
        files[i].size = 0;
        files[i].mode = 0;
    }
}

bool tarsau_is_text_file(const unsigned char *buffer, size_t size) {
    if (buffer == NULL) {
        return false;
    }

    for (size_t i = 0; i < size; ++i) {
        if (buffer[i] > 0x7F) {
            return false;
        }
    }

    return true;
}

int tarsau_ensure_parent_dirs(const char *path) {
    char *copy = tarsau_strdup(path);
    if (copy == NULL) {
        return -1;
    }

    char *slash = strrchr(copy, '/');
    if (slash == NULL) {
        free(copy);
        return 0;
    }

    *slash = '\0';
    int result = tarsau_mkdir_p(copy, 0755);
    free(copy);
    return result;
}

int tarsau_mkdir_p(const char *path, mode_t mode) {
    if (path == NULL || *path == '\0') {
        return 0;
    }

    char *mutable_path = tarsau_strdup(path);
    if (mutable_path == NULL) {
        return -1;
    }

    size_t length = strlen(mutable_path);
    if (length == 0) {
        free(mutable_path);
        return 0;
    }

    for (size_t i = 1; i < length; ++i) {
        if (mutable_path[i] == '/') {
            mutable_path[i] = '\0';
            if (tarsau_mkdir_compat(mutable_path, mode) != 0 && errno != EEXIST) {
                free(mutable_path);
                return -1;
            }
            mutable_path[i] = '/';
        }
    }

    if (tarsau_mkdir_compat(mutable_path, mode) != 0 && errno != EEXIST) {
        free(mutable_path);
        return -1;
    }

    free(mutable_path);
    return 0;
}

static int read_file_into_memory(const char *path, unsigned char **buffer_out, size_t *size_out, mode_t *mode_out) {
    int fd = open(path, O_RDONLY | O_BINARY);
    if (fd < 0) {
        return -1;
    }

    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        close(fd);
        return -1;
    }

    if ((uint64_t)st.st_size > TARSAU_MAX_ARCHIVE_SIZE) {
        close(fd);
        return -1;
    }

    size_t size = (size_t)st.st_size;
    unsigned char *buffer = malloc(size > 0 ? size : 1);
    if (buffer == NULL) {
        close(fd);
        return -1;
    }

    size_t offset = 0;
    while (offset < size) {
        ssize_t chunk = read(fd, buffer + offset, size - offset);
        if (chunk < 0) {
            if (errno == EINTR) {
                continue;
            }
            free(buffer);
            close(fd);
            return -1;
        }
        if (chunk == 0) {
            break;
        }
        offset += (size_t)chunk;
    }

    close(fd);

    if (offset != size) {
        free(buffer);
        return -1;
    }

    if (!tarsau_is_text_file(buffer, size)) {
        free(buffer);
        return -1;
    }

    *buffer_out = buffer;
    *size_out = size;
    *mode_out = st.st_mode & 0777;
    return 0;
}
