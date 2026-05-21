#define _POSIX_C_SOURCE 200809L

#include "tarsau.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int run_build_mode(int argc, char **argv);
static int run_extract_mode(int argc, char **argv);

int tarsau_run(int argc, char **argv) {
    if (argc < 2) {
        tarsau_print_usage();
        return 1;
    }

    if (strcmp(argv[1], "-b") == 0) {
        return run_build_mode(argc, argv);
    }

    if (strcmp(argv[1], "-a") == 0) {
        return run_extract_mode(argc, argv);
    }

    tarsau_print_usage();
    return 1;
}

static int run_build_mode(int argc, char **argv) {
    TarSauInputFile files[TARSAU_MAX_INPUT_FILES];
    size_t file_count = 0;
    char *archive_path = NULL;

    if (tarsau_collect_input_files(argc, argv, files, &file_count, &archive_path) != 0) {
        return 1;
    }

    if (file_count == 0) {
        tarsau_print_error("Arsivleme icin en az bir giris dosyasi gereklidir!");
        free(archive_path);
        return 1;
    }

    if (archive_path == NULL) {
        archive_path = tarsau_strdup("a.sau");
        if (archive_path == NULL) {
            tarsau_print_error("Bellek ayrilmasi basarisiz oldu!");
            tarsau_free_input_files(files, file_count);
            return 1;
        }
    }

    if (!tarsau_has_sau_extension(archive_path)) {
        tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
        free(archive_path);
        tarsau_free_input_files(files, file_count);
        return 1;
    }

    int result = tarsau_build_archive(archive_path, files, file_count);
    free(archive_path);
    tarsau_free_input_files(files, file_count);
    return result;
}

static int run_extract_mode(int argc, char **argv) {
    if (argc < 3 || argc > 4) {
        tarsau_print_usage();
        return 1;
    }

    if (!tarsau_has_sau_extension(argv[2])) {
        tarsau_print_error("Arsiv dosyasi uygunsuz veya bozuk!");
        return 1;
    }

    const char *output_dir = NULL;
    if (argc == 4) {
        output_dir = argv[3];
    }

    return tarsau_extract_archive(argv[2], output_dir);
}