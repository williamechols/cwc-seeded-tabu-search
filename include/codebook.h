#ifndef CODEBOOK_H
#define CODEBOOK_H

#include <stdint.h>
#include <stdbool.h>

typedef struct
{
    uint64_t *words;
    int count;
    int capacity;
    int n;
    int w;
    int d;
} Codebook;

typedef struct
{
    bool success;
    char *reason;
    char *method;
    char *result_path;
} SBSTResult;

bool verify(const Codebook *code);
Codebook load_codebook_from_file(char *filepath);
char *save_codebook_to_file(const Codebook *code);
SBSTResult direct_seed_improve(Codebook *code);
SBSTResult neighbor_seed_improve(Codebook *neighbor, int target_n, int target_d, int target_w, int target_s);
void print_result(SBSTResult res);

#endif