#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <string.h>

#include "verify.h"
#include "codebook.h"

int ends_with(const char *str, const char *suffix)
{
    size_t str_len = strlen(str);
    size_t suffix_len = strlen(suffix);
    if (suffix_len > str_len)
        return 0;
    return strcmp(str + (str_len - suffix_len), suffix) == 0;
}

int verify_dir(const char *dir_path)
{
    DIR *dir = opendir(dir_path);
    if (dir == NULL)
    {
        perror("opendir");
        return 1;
    }

    struct dirent *entry;
    bool found_error = false;
    while ((entry = readdir(dir)) != NULL)
    {
        if (ends_with(entry->d_name, ".txt"))
        {
            char filepath[64] = "";
            strcat(filepath, dir_path);
            if (strcmp(&dir_path[strlen(dir_path) - 1], "/") != 0)
            {
                strcat(filepath, "/");
            }
            strcat(filepath, entry->d_name);

            Codebook code = load_codebook_from_file(filepath);
            if (!verify(&code))
            {
                found_error = true;
                printf("Error: Invalid code in %s.\n", filepath);
            }

            char expected_filename[64];
            snprintf(expected_filename, sizeof(expected_filename), "%d_%d_%d_%d.txt", code.n, code.d, code.w, code.count);

            if (strcmp(entry->d_name, expected_filename) != 0)
            {
                found_error = true;
                printf("Error: Code in %s should be renamed to %s. (n: %d, d: %d, w: %d, word count: %d)\n", entry->d_name, expected_filename, code.n, code.d, code.w, code.count);
            }

            free(code.words);
        }
    }

    closedir(dir);

    if (found_error)
    {
        return 1;
    }
    else
    {
        printf("All files in %s are valid codes.\n", dir_path);
        return 0;
    }
}