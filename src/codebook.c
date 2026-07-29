#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <limits.h>

#include "codebook.h"
#include "bit_swap_tabu.h"

Codebook empty_codebook(void)
{
    return (Codebook){0};
}

uint64_t mask_for_n(int n)
{
    return n == 64 ? UINT64_MAX : ((1ULL << n) - 1ULL);
}

bool ensure_capacity(Codebook *code, int required_capacity)
{
    if (code->capacity >= required_capacity)
        return true;

    int new_capacity = code->capacity > 0 ? code->capacity : 64;
    while (new_capacity < required_capacity)
        new_capacity *= 2;

    uint64_t *tmp = realloc(code->words, new_capacity * sizeof(uint64_t));
    if (!tmp)
        return false;

    code->words = tmp;
    code->capacity = new_capacity;
    return true;
}

bool verify(const Codebook *code)
{
    if (!code || !code->words || code->count < 0 || code->n <= 0 || code->n > 64 || code->w < 0 || code->w > code->n)
        return false;

    uint64_t valid_mask = mask_for_n(code->n);

    for (int i = 0; i < code->count; ++i)
    {
        // length
        if ((code->words[i] & ~valid_mask) != 0)
        {
            return false;
        }

        // weight
        if (__builtin_popcountll(code->words[i]) != code->w)
        {
            return false;
        }

        // distance
        for (int j = i + 1; j < code->count; ++j)
        {
            if (__builtin_popcountll(code->words[i] ^ code->words[j]) < code->d)
            {
                return false;
            }
        }
    }
    return true;
}

Codebook load_codebook_from_file(char *filepath)
{
    FILE *fp = fopen(filepath, "r");
    if (!fp)
    {
        perror("fopen");
        return empty_codebook();
    }

    Codebook code = {.capacity = 64};
    code.words = malloc(code.capacity * sizeof(uint64_t));
    if (!code.words)
    {
        fclose(fp);
        perror("malloc");
        return empty_codebook();
    }

    char line[256];
    int line_number = 0;
    while (fgets(line, sizeof(line), fp))
    {
        line_number++;
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0')
            continue; // skip blank lines

        size_t len = strlen(line);
        if (len > 64)
        {
            fprintf(stderr, "Invalid line %d: length %zu exceeds the 64-bit limit.\n", line_number, len);
            free(code.words);
            fclose(fp);
            return empty_codebook();
        }

        if (code.n == 0)
            code.n = (int)len;
        else if ((int)len != code.n)
        {
            fprintf(stderr, "Invalid line %d: expected length %d, got %zu.\n", line_number, code.n, len);
            free(code.words);
            fclose(fp);
            return empty_codebook();
        }

        uint64_t word = 0;
        for (size_t i = 0; i < len; i++)
        {
            if (line[i] != '0' && line[i] != '1')
            {
                fprintf(stderr, "Invalid line %d: expected only 0/1 characters.\n", line_number);
                free(code.words);
                fclose(fp);
                return empty_codebook();
            }

            // word = (word << 1) | (uint64_t)(line[i] == '1');
            if (line[i] == '1')
                word |= 1ULL << i;
        }

        int word_weight = __builtin_popcountll(word);
        if (code.count == 0)
            code.w = word_weight;
        else if (word_weight != code.w)
        {
            fprintf(stderr, "Invalid line %d: expected weight %d, got %d.\n", line_number, code.w, word_weight);
            free(code.words);
            fclose(fp);
            return empty_codebook();
        }

        if (!ensure_capacity(&code, code.count + 1))
        {
            free(code.words);
            fclose(fp);
            perror("realloc");
            return empty_codebook();
        }

        code.words[code.count++] = word;
    }

    fclose(fp);

    if (code.count == 0)
    {
        fprintf(stderr, "No lines read from %s.\n", filepath);
        free(code.words);
        return empty_codebook();
    }

    code.d = INT_MAX;
    for (int i = 0; i < code.count; ++i)
    {
        for (int j = i + 1; j < code.count; ++j)
        {
            int dist = __builtin_popcountll(code.words[i] ^ code.words[j]);
            if (dist < code.d)
            {
                code.d = dist;
            }
        }
    }
    if (code.d == INT_MAX)
        code.d = 0;

    if (!verify(&code))
    {
        fprintf(stderr, "Invalid codebook: parsed parameters did not verify.\n");
        free(code.words);
        return empty_codebook();
    }

    return code;
}

char *save_codebook_to_file(const Codebook *code)
{
    char *filepath = malloc(64 * sizeof(char));
    snprintf(filepath, 64, "codes/%d_%d_%d_%d.txt", code->n, code->d, code->w, code->count);

    FILE *fp = fopen(filepath, "w");
    if (!fp)
    {
        perror("fopen");
        return NULL;
    }

    for (int i = 0; i < code->count; i++)
    {
        for (int b = 0; b < code->n; b++)
        {
            int bit = (code->words[i] >> b) & 1U;
            fprintf(fp, "%d", bit);
        }
        if (i + 1 < code->count)
            fprintf(fp, "\n");
    }

    fclose(fp);
    printf("Saved codebook to %s.\n", filepath);

    return filepath;
}

bool contains_word(const Codebook *code, uint64_t x)
{
    for (int i = 0; i < code->count; i++)
    {
        if (code->words[i] == x)
            return true;
    }

    return false;
}

bool next_same_popcount(uint64_t x, uint64_t *next)
{
    uint64_t u = x & (0ULL - x);
    uint64_t v = x + u;
    if (v == 0)
        return false;

    *next = v + (((v ^ x) / u) >> 2);
    return *next > x;
}

int penalty_against_codebook(const Codebook *code, uint64_t x, int d)
{
    int penalty = 0;

    for (int i = 0; i < code->count; i++)
    {
        int dist = __builtin_popcountll(x ^ code->words[i]);

        if (dist < d)
            penalty += d - dist;
    }

    return penalty;
}

bool best_additional_words(const Codebook *code, uint64_t **out_words, int *out_count, int *out_penalty)
{
    if (!verify(code) || code->w > code->n)
    {
        return false;
    }

    uint64_t *best = NULL;
    int best_cap = 0;
    int num_best = 0;
    int best_penalty = INT_MAX;

    uint64_t x = code->w == 64 ? UINT64_MAX : ((1ULL << code->w) - 1ULL);
    uint64_t valid_mask = mask_for_n(code->n);

    while ((x & ~valid_mask) == 0)
    {
        if (!contains_word(code, x))
        {
            int penalty = penalty_against_codebook(code, x, code->d);
            if (penalty == best_penalty)
            {
                if (num_best == best_cap)
                {
                    int new_cap = best_cap ? best_cap * 2 : 4;
                    uint64_t *tmp = realloc(best, (size_t)new_cap * sizeof(uint64_t));
                    if (!tmp)
                    {
                        free(best);
                        return false;
                    }
                    best = tmp;
                    best_cap = new_cap;
                }
                best[num_best] = x;
                num_best++;
            }
            else if (penalty < best_penalty)
            {
                if (best_cap == 0)
                {
                    best_cap = 4;
                    best = malloc((size_t)best_cap * sizeof(uint64_t));
                    if (!best)
                    {
                        return false;
                    }
                }
                best[0] = x;
                num_best = 1;
                best_penalty = penalty;
            }
        }

        if (code->w == 0 || !next_same_popcount(x, &x))
            break;
    }

    if (best_penalty == INT_MAX)
    {
        free(best);
        return false;
    }

    *out_words = best;
    *out_count = num_best;
    if (out_penalty)
    {
        *out_penalty = best_penalty;
    }

    return true;
}

bool copy_codebook(const Codebook *src, Codebook *dst)
{
    if (!src || !dst)
    {
        return false;
    }

    *dst = *src;
    dst->words = NULL;

    if (src->capacity > 0)
    {
        dst->words = malloc((size_t)src->capacity * sizeof(uint64_t));
        if (!dst->words)
        {
            return false;
        }

        memcpy(dst->words, src->words, (size_t)src->count * sizeof(uint64_t));
    }

    return true;
}

SBSTResult failed_result(char *method_name, char *reason)
{
    SBSTResult res = {.success = false, .reason = reason, .method = method_name};
    return res;
}

SBSTResult successful_result(char *method_name, char *result_path)
{
    SBSTResult res = {.success = true, .method = method_name, .result_path = result_path};
    return res;
}

SBSTResult direct_seed_improve(Codebook *code)
{
    char *method_name = "direct_seed";
    bool improved_result = false;

    if (!verify(code))
    {
        printf("Input codebook is invalid.\n");
        return failed_result(method_name, "invalid_seed_codebook");
    }
    else
    {
        printf("Valid seed: A(%d,%d,%d) >= %d.\n", code->n, code->d, code->w, code->count);
    }

    uint64_t *new_words = NULL;
    int new_word_count = 0;
    int added_penalty = 0;
    if (!best_additional_words(code, &new_words, &new_word_count, &added_penalty))
    {
        printf("No additional word exists in W(%d,%d) outside the current codebook.\n", code->n, code->w);
        return failed_result(method_name, "no_additional_word");
    }

    if (!ensure_capacity(code, code->count + 1))
    {
        perror("realloc");
        return failed_result(method_name, "realloc");
    }

    printf("Identified %d additional words, each with penalty %d.\n", new_word_count, added_penalty);

    char *result_path = NULL;
    int max_attempts = 4 * new_word_count;
    for (int r = 0; r < max_attempts; r++)
    {
        // from minimum-penalty additional words, choose one to try at random
        int i = rand() % new_word_count;

        Codebook attempt = empty_codebook();
        copy_codebook(code, &attempt);

        // add the new word
        attempt.words[attempt.count] = new_words[i];
        attempt.count++;

        printf("Attempting bit-swap tabu search with additional word #%d... (Attempt #%d/%d)\n", i + 1, r + 1, max_attempts);
        uint64_t *init_words = attempt.words;
        attempt.words = bit_swap_tabu_engine(attempt.n, attempt.w, attempt.d, attempt.count, init_words);
        free(init_words);

        // NOTE: it would be good to identify if a response by bit_swap_tabu_engine is even expected to be a valid code
        if (verify(&attempt))
        {
            printf("Verified result: A(%d,%d,%d) >= %d.\n", attempt.n, attempt.d, attempt.w, attempt.count);
            result_path = save_codebook_to_file(&attempt);
            improved_result = true;
            break;
        }

        free(attempt.words);
    }

    free(new_words);

    if (!improved_result)
    {
        return failed_result(method_name, "no_improvement");
    }
    if (!result_path)
    {
        return failed_result(method_name, "failed_save");
    }

    return successful_result(method_name, result_path);
}

SBSTResult neighbor_seed_improve(Codebook *neighbor, int target_n, int target_d, int target_w, int target_s)
{
    char *method_name = "neighbor_seed";

    // validation
    if (neighbor->d < target_d)
    {
        printf("Error: seed has Hamming distance %d, incompatible with target of %d.\n", neighbor->d, target_d);
        return failed_result(method_name, "incompatible_distance");
    }
    if (neighbor->w != target_w)
    {
        printf("Error: seed has weight %d, incompatible with target of %d.\n", neighbor->w, target_w);
        return failed_result(method_name, "incompatible_weight");
    }
    if (!verify(neighbor))
    {
        printf("Neighbor seed is invalid.\n");
        return failed_result(method_name, "neighbor_seed_invalid");
    }
    else
    {
        printf("Valid neighbor seed: A(%d,%d,%d) >= %d.\n", neighbor->n, neighbor->d, neighbor->w, neighbor->count);
    }

    Codebook target = empty_codebook();
    target.n = target_n;
    target.d = target_d;
    target.w = target_w;

    int best_seed_count = 0;
    int best_seed_capacity = 0;
    uint64_t *best_seed = NULL;

    if (target_n == neighbor->n - 1)
    { // Direct shortening
        printf("Direct shortening...\n");

        // loop over coordinates
        for (int i = 0; i < neighbor->n; ++i)
        {
            int count = 0;
            int capacity = 64;
            uint64_t *potential_words = malloc(capacity * sizeof(uint64_t));
            if (!potential_words)
            {
                perror("Error: malloc failed to allocate for potential_words.\n");
                free(best_seed);
                return failed_result(method_name, "malloc");
            }

            // loop over words
            for (int j = 0; j < neighbor->count; ++j)
            {
                uint64_t word = neighbor->words[j];
                if (((word >> i) & 1ULL) == 0) // check if digit i is 0
                {
                    // realloc if necessary
                    if (count >= capacity)
                    {
                        capacity *= 2;
                        uint64_t *tmp = realloc(potential_words, capacity * sizeof(uint64_t));
                        if (!tmp)
                        {
                            perror("Error: failed to realloc for potential_words.\n");
                            free(potential_words);
                            free(best_seed);
                            return failed_result(method_name, "realloc");
                        }
                        potential_words = tmp;
                    }

                    // append word without digit i
                    potential_words[count] = (word & ((1ULL << i) - 1ULL)) | ((word >> (i + 1)) << i);
                    count++;
                }
            }

            // Save best found seed
            if (count > best_seed_count)
            {
                free(best_seed);

                best_seed = potential_words;
                best_seed_count = count;
                best_seed_capacity = capacity;

                potential_words = NULL;
            }
            free(potential_words);
        }

        // Set target to largest potential seed
        if (!best_seed)
        {
            printf("Error: No shortening candidate found.\n");
            return failed_result(method_name, "no_candidate");
        }
        target.words = best_seed;
        target.count = best_seed_count;
        target.capacity = best_seed_capacity;
    }
    else if (target_n == neighbor->n + 1)
    { // Zero-slice lengthening
        printf("Zero-slice lengthening...\n");

        int needed = target_s - neighbor->count;

        if (needed < 0)
        {
            printf("Error: Neighbor size %d already exceeds target size %d.\n", neighbor->count, target_s);
            return failed_result(method_name, "neighbor_size_exceeds_target");
        }
        if (needed > 0 && target.w == 0)
        {
            printf("Error: Cannot construct 1y words of weight 0.\n");
            return failed_result(method_name, "zero_weight");
        }
        if (!ensure_capacity(&target, target_s))
        {
            printf("Error: could not allocate target.\n");
            return failed_result(method_name, "alloc");
        }

        // zero-prefixing
        for (int i = 0; i < neighbor->count; ++i)
        {
            target.words[target.count] = neighbor->words[i] << 1;
            target.count++;
        }

        // feasible set
        int feasible_count = 0;
        int feasible_capacity = 0;
        uint64_t *feasible = NULL;

        int y_weight = target_w - 1;

        if (needed > 0)
        {
            // initialize y to be the binary value where last y_weight values are 1
            uint64_t y = y_weight == 0 ? 0 : ((1ULL << y_weight) - 1ULL);

            uint64_t valid_mask = mask_for_n(neighbor->n);

            while ((y & ~valid_mask) == 0)
            {
                bool valid = true;

                for (int i = 0; i < neighbor->count; ++i)
                {
                    int distance = __builtin_popcountll(y ^ neighbor->words[i]);
                    if (distance < target_d - 1)
                    {
                        valid = false;
                        break;
                    }
                }

                if (valid)
                {
                    if (feasible_count == feasible_capacity)
                    {
                        int new_capacity = feasible_capacity ? feasible_capacity * 2 : 64;
                        uint64_t *tmp = realloc(feasible, new_capacity * sizeof(*feasible));
                        if (!tmp)
                        {
                            free(feasible);
                            free(target.words);
                            return failed_result(method_name, "realloc");
                        }

                        feasible = tmp;
                        feasible_capacity = new_capacity;
                    }

                    feasible[feasible_count] = y;
                    feasible_count++;
                }

                if (y_weight == 0 || !next_same_popcount(y, &y))
                    break;
            }
        }

        // fill from feasible
        while (needed > 0)
        {
            if (feasible_count == 0)
            {
                printf("Constructed %d of the required %d zero-slice words.\n", target_s - neighbor->count - needed, needed);
                break; // continue adding words using padding
            }

            // select random word
            int select_index = rand() % feasible_count;
            uint64_t u = feasible[select_index];

            // add chosen word with a prefixed 1
            target.words[target.count] = (u << 1) | 1ULL;
            target.count++;
            needed--;

            // remove newly-infeasible from the feasible set
            int write_index = 0;
            for (int i = 0; i < feasible_count; ++i)
            {
                if (i == select_index)
                    continue;

                if (__builtin_popcountll(feasible[i] ^ u) >= target_d)
                    feasible[write_index++] = feasible[i];
            }

            feasible_count = write_index;
        }

        free(feasible);
    }
    else
    {
        printf("Error: seed has length %d, incompatible with target of %d.\n", neighbor->n, target_n);
        return failed_result(method_name, "incompatible_length");
    }

    printf("Padding to target size...\n");

    if (target.count > target_s)
    {
        printf("Error: Seed size %d exceeds target size %d.\n", target.count, target_s);
        free(target.words);
        return failed_result(method_name, "seed_exceeds_target_size");
    }

    // pad
    uint64_t *new_words = NULL;
    int new_word_count = 0;
    int added_penalty = 0;
    if (target.count < target_s)
    {
        if (!best_additional_words(&target, &new_words, &new_word_count, &added_penalty))
        {
            printf("No additional word exists in W(%d,%d) outside the current codebook.\n", target.n, target.w);
            free(target.words);
            return failed_result(method_name, "no_additional_words");
        }
    }

    while (target.count < target_s)
    {
        if (!ensure_capacity(&target, target.count + 1))
        {
            perror("Error: could not ensure capacity for target.\n");
            free(new_words);
            free(target.words);
            return failed_result(method_name, "malloc");
        }

        target.words[target.count] = new_words[rand() % new_word_count];
        target.count++;
    }

    free(new_words);
    new_words = NULL;

    // tabu search
    printf("Attempting bit-swap tabu search...\n");
    uint64_t *init_words = target.words;
    target.words = bit_swap_tabu_engine(target.n, target.w, target.d, target.count, init_words);
    free(init_words);

    char *result_path = NULL;
    if (verify(&target))
    {
        printf("Verified result: A(%d,%d,%d) >= %d.\n", target.n, target.d, target.w, target.count);
        result_path = save_codebook_to_file(&target);
        free(target.words);
        if (!result_path)
        {
            return failed_result(method_name, "failed_save");
        }
        return successful_result(method_name, result_path);
    }

    printf("No improvement found.\n");
    free(target.words);
    return failed_result(method_name, "no_improvement");
}

void print_result(SBSTResult res)
{
    char str[256];
    if (res.success)
    {
        snprintf(str, sizeof(str), "{\"success\":true, \"method\":\"%s\", \"result_path\":\"%s\"}", res.method, res.result_path);
    }
    else
    {
        snprintf(str, sizeof(str), "{\"success\":false, \"method\":\"%s\", \"reason\":\"%s\"}", res.method, res.reason);
    }
    printf("SBSTResult %s\n", str);
}
