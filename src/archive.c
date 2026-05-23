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

static int write_all(int fd, const void *buffer, size_t size);
static int read_exact(int fd, void *buffer, size_t size);
static int parse_unsigned_size(const char *text, size_t *value_out);

static int apply_permissions(const char *path, mode_t mode) {
    if (chmod(path, mode) != 0) {
        return -1;
    }
    return 0;
}

int tarsau_build_archive(const char *archive_path,
                         TarSauInputFile *files,
                         size_t file_count) {
    size_t section_size = 0;
    for (size_t i =  0; i < file_count; ++i) {
        int record_len = snprintf(NULL,
                                  0,
                                  "|%s,%03o,%lu|",
                                  files[i].name,
                                  (unsigned int)(files[i].mode & 0777),
                                  (unsigned long)files[i].size);
        if (record_len < 0) {
            tarsau_print_error("Kayit olusturulamadi!");
            return 1;
        }
        section_size += (size_t)record_len;
    }

    char size_prefix[11];
    snprintf(size_prefix, sizeof(size_prefix), "%010lu", (unsigned long)section_size);

    int fd = open(archive_path, O_CREAT | O_TRUNC | O_WRONLY | O_BINARY, 0644);
    if (fd < 0) {
        tarsau_print_error("Arsiv olusturulamadi!");
        return 1;
    }

    if (write_all(fd, size_prefix, 10) != 0) {
        close(fd);
        tarsau_print_error("Arsiv yazilamadi!");
        return 1;
    }

    for (size_t i = 0; i < file_count; ++i) {
        char record[1024];
        int written = snprintf(record,
                               sizeof(record),
                               "|%s,%03o,%lu|",
                               files[i].name,
                               (unsigned int)(files[i].mode & 0777),
                               (unsigned long)files[i].size);
        if (written < 0 || (size_t)written >= sizeof(record)) {
            close(fd);
            tarsau_print_error("Kayit olusturulamadi!");
            return 1;
        }

        if (write_all(fd, record, (size_t)written) != 0) {
            close(fd);
            tarsau_print_error("Arsiv yazilamadi!");
            return 1;
        }
    }

    for (size_t i = 0; i < file_count; ++i) {
        if (files[i].size > 0 && write_all(fd, files[i].data, files[i].size) != 0) {
            close(fd);
            tarsau_print_error("Arsiv yazilamadi!");
            return 1;
        }
    }

    close(fd);
    printf("Dosyalar birlestirildi.\n");
    return 0;
}

int tarsau_extract_archive(const char *archive_path, const char *output_dir) {
    typedef struct {
        char *name;
        mode_t mode;
        size_t size;
    } ArchiveEntry;

    int fd = open(archive_path, O_RDONLY | O_BINARY);
    if (fd < 0) {
        tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
        return 1;
    }

    char size_text[11];
    if (read_exact(fd, size_text, 10) != 0) {
        close(fd);
        tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
        return 1;
    }
    size_text[10] = '\0';

    size_t org_size = 0;
    if (parse_unsigned_size(size_text, &org_size) != 0) {
        close(fd);
        tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
        return 1;
    }

    char *org_buffer = malloc(org_size + 1);
    if (org_buffer == NULL) {
        close(fd);
        tarsau_print_error("Bellek ayrilmasi basarisiz oldu!");
        return 1;
    }

    if (read_exact(fd, org_buffer, org_size) != 0) {
        free(org_buffer);
        close(fd);
        tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
        return 1;
    }
    org_buffer[org_size] = '\0';

    if (output_dir != NULL) {
        if (tarsau_mkdir_p(output_dir, 0755) != 0) {
            free(org_buffer);
            close(fd);
            tarsau_print_error("Cikis dizini olusturulamadi!");
            return 1;
        }
    }

    size_t cursor = 0;
    char *output_root = NULL;
    ArchiveEntry entries[TARSAU_MAX_INPUT_FILES];
    size_t entry_count = 0;
    if (output_dir != NULL) {
        output_root = tarsau_strdup(output_dir);
        if (output_root == NULL) {
            free(org_buffer);
            close(fd);
            tarsau_print_error("Bellek ayrilmasi basarisiz oldu!");
            return 1;
        }
    }

    while (cursor < org_size) {
        if (org_buffer[cursor] != '|') {
            free(output_root);
            free(org_buffer);
            close(fd);
            tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
            return 1;
        }

        ++cursor;
        char *name = org_buffer + cursor;
        char *comma1 = strchr(name, ',');
        if (comma1 == NULL) {
            free(output_root);
            free(org_buffer);
            close(fd);
            tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
            return 1;
        }
        *comma1 = '\0';

        char *perm_text = comma1 + 1;
        char *comma2 = strchr(perm_text, ',');
        if (comma2 == NULL) {
            free(output_root);
            free(org_buffer);
            close(fd);
            tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
            return 1;
        }
        *comma2 = '\0';

        char *size_text_entry = comma2 + 1;
        char *end_record = strchr(size_text_entry, '|');
        if (end_record == NULL) {
            free(output_root);
            free(org_buffer);
            close(fd);
            tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
            return 1;
        }
        *end_record = '\0';

        size_t file_size = 0;
        if (parse_unsigned_size(size_text_entry, &file_size) != 0) {
            free(output_root);
            free(org_buffer);
            close(fd);
            tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
            return 1;
        }

        if (entry_count >= TARSAU_MAX_INPUT_FILES) {
            free(output_root);
            free(org_buffer);
            close(fd);
            tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
            return 1;
        }

        entries[entry_count].name = tarsau_strdup(name);
        if (entries[entry_count].name == NULL) {
            free(output_root);
            free(org_buffer);
            close(fd);
            tarsau_print_error("Bellek ayrilmasi basarisiz oldu!");
            return 1;
        }

        errno = 0;
        char *end_perm = NULL;
        long perm_value = strtol(perm_text, &end_perm, 8);
        if (errno != 0 || end_perm == perm_text || *end_perm != '\0') {
            free(entries[entry_count].name);
            free(output_root);
            free(org_buffer);
            close(fd);
            tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
            return 1;
        }

        entries[entry_count].mode = (mode_t)perm_value;
        entries[entry_count].size = file_size;
        ++entry_count;
        cursor = (size_t)(end_record - org_buffer) + 1;
    }

    if (cursor != org_size) {
        for (size_t i = 0; i < entry_count; ++i) {
            free(entries[i].name);
        }
        free(output_root);
        free(org_buffer);
        close(fd);
        tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
        return 1;
    }

    for (size_t i = 0; i < entry_count; ++i) {
        char *target_name = NULL;
        if (output_root != NULL) {
            size_t needed = strlen(output_root) + 1 + strlen(entries[i].name) + 1;
            target_name = malloc(needed);
            if (target_name == NULL) {
                for (size_t j = 0; j < entry_count; ++j) {
                    free(entries[j].name);
                }
                free(output_root);
                free(org_buffer);
                close(fd);
                tarsau_print_error("Bellek ayrilmasi basarisiz oldu!");
                return 1;
            }
            snprintf(target_name, needed, "%s/%s", output_root, entries[i].name);
        } else {
            target_name = tarsau_strdup(entries[i].name);
            if (target_name == NULL) {
                for (size_t j = 0; j < entry_count; ++j) {
                    free(entries[j].name);
                }
                free(output_root);
                free(org_buffer);
                close(fd);
                tarsau_print_error("Bellek ayrilmasi basarisiz oldu!");
                return 1;
            }
        }

        if (tarsau_ensure_parent_dirs(target_name) != 0) {
            free(target_name);
            for (size_t j = 0; j < entry_count; ++j) {
                free(entries[j].name);
            }
            free(output_root);
            free(org_buffer);
            close(fd);
            tarsau_print_error("Dizin olusturulamadi!");
            return 1;
        }

        int out_fd = open(target_name, O_CREAT | O_TRUNC | O_WRONLY | O_BINARY, 0644);
        if (out_fd < 0) {
            free(target_name);
            for (size_t j = 0; j < entry_count; ++j) {
                free(entries[j].name);
            }
            free(output_root);
            free(org_buffer);
            close(fd);
            tarsau_print_error("Cikti dosyasi olusturulamadi!");
            return 1;
        }

        if (entries[i].size > 0) {
            char *data = malloc(entries[i].size);
            if (data == NULL) {
                close(out_fd);
                free(target_name);
                for (size_t j = 0; j < entry_count; ++j) {
                    free(entries[j].name);
                }
                free(output_root);
                free(org_buffer);
                close(fd);
                tarsau_print_error("Bellek ayrilmasi basarisiz oldu!");
                return 1;
            }

            if (read_exact(fd, data, entries[i].size) != 0 || write_all(out_fd, data, entries[i].size) != 0) {
                free(data);
                close(out_fd);
                free(target_name);
                for (size_t j = 0; j < entry_count; ++j) {
                    free(entries[j].name);
                }
                free(output_root);
                free(org_buffer);
                close(fd);
                tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
                return 1;
            }
            free(data);
        }

        close(out_fd);

        if (apply_permissions(target_name, entries[i].mode) != 0) {
            free(target_name);
            for (size_t j = 0; j < entry_count; ++j) {
                free(entries[j].name);
            }
            free(output_root);
            free(org_buffer);
            close(fd);
            tarsau_print_error("Dosya izinleri uygulanamadi!");
            return 1;
        }

        free(target_name);
    }

    const char *dir = output_root != NULL ? output_root : ".";
    printf("%s dizininde ", dir);
    for (size_t i = 0; i < entry_count; ++i) {
        if (i > 0 && i == entry_count - 1) {
            printf(" ve ");
        } else if (i > 0) {
            printf(", ");
        }
        printf("%s", entries[i].name);
    }
    printf(" dosyalari acildi.\n");

    for (size_t i = 0; i < entry_count; ++i) {
        free(entries[i].name);
    }
    free(output_root);
    free(org_buffer);
    close(fd);
    return 0;
}

static int write_all(int fd, const void *buffer, size_t size) {
    const unsigned char *data = buffer;
    size_t written = 0;

    while (written < size) {
        ssize_t result = write(fd, data + written, size - written);
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (result == 0) {
            return -1;
        }
        written += (size_t)result;
    }

    return 0;
}

static int read_exact(int fd, void *buffer, size_t size) {
    unsigned char *data = buffer;
    size_t read_total = 0;

    while (read_total < size) {
        ssize_t result = read(fd, data + read_total, size - read_total);
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (result == 0) {
            return -1;
        }
        read_total += (size_t)result;
    }

    return 0;
}

static int parse_unsigned_size(const char *text, size_t *value_out) {
    if (text == NULL || *text == '\0') {
        return -1;
    }

    char *end = NULL;
    errno = 0;
    unsigned long long value = strtoull(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0') {
        return -1;
    }

    *value_out = (size_t)value;
    return 0;
}
