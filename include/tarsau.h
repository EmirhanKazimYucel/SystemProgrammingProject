#ifndef TARSAU_H
#define TARSAU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define TARSAU_MAX_INPUT_FILES 32
#define TARSAU_MAX_ARCHIVE_SIZE (200ULL * 1024ULL * 1024ULL)

typedef struct {
    char *name;
    char *path;
    size_t size;
    mode_t mode;
    unsigned char *data;
} TarSauInputFile;

typedef struct {
    int verbose;
} TarSauOptions;

int tarsau_run(int argc, char **argv);

int tarsau_build_archive(const char *archive_path,
                         TarSauInputFile *files,
                         size_t file_count);

int tarsau_extract_archive(const char *archive_path,
                           const char *output_dir);

int tarsau_collect_input_files(int argc,
                              char **argv,
                              TarSauInputFile *files,
                              size_t *file_count,
                              char **archive_path_out);

void tarsau_free_input_files(TarSauInputFile *files, size_t file_count);

bool tarsau_is_text_file(const unsigned char *buffer, size_t size);
bool tarsau_has_sau_extension(const char *path);
char *tarsau_path_basename(const char *path);
char *tarsau_strdup(const char *text);
int tarsau_ensure_parent_dirs(const char *path);
int tarsau_mkdir_p(const char *path, mode_t mode);

void tarsau_print_usage(void);
void tarsau_print_error(const char *message);

#endif