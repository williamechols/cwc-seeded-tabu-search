#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "codebook.h"
#include "verify.h"
#include "bit_swap_tabu.h"

int main(int argc, char *argv[])
{
    // flags
    bool filepath_provided_flag = false;
    bool target_params_flag = false;
    bool verify_all_flag = false;

    // inputs
    char *target_params = NULL;
    char *seed_filepath = NULL;
    unsigned int rng_seed = 1;
    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc)
        {
            filepath_provided_flag = true;
            seed_filepath = argv[i + 1];
            i++;
        }
        else if (strcmp(argv[i], "--target") == 0 && i + 1 < argc)
        {
            target_params_flag = true;
            target_params = argv[i + 1];
            i++;
        }
        else if (strcmp(argv[i], "--rng-seed") == 0 && i + 1 < argc)
        {
            unsigned long rng_value = strtoul(argv[++i], NULL, 10);
            rng_seed = (unsigned int)rng_value;
        }
        else if (strcmp(argv[i], "--verify-all") == 0)
        {
            verify_all_flag = true;
        }
    }
    srand(rng_seed);

    // input validation
    if (target_params_flag && !filepath_provided_flag)
    {
        printf("Error: Cannot use --target [n,d,w,s] without --seed [filepath].\n");
        return 1;
    }
    if (!filepath_provided_flag && !target_params_flag && !verify_all_flag)
    {
        printf("Usage: sbst [OPTIONS]\n\n"
               "Options:\n"
               "  --seed <seed_filepath>\n"
               "        Improve a seed with existing parameters\n\n"
               "  --target <n,d,w,s>\n"
               "        Specify parameters (n,d,w) and target size s\n\n"
               "  --rng-seed <r>\n"
               "        Specify srand seed as unsigned int\n\n"
               "  --verify-all\n"
               "        Verify that all certificates in ./codes are valid\n");
    }

    // actions
    if (verify_all_flag)
    {
        if (verify_dir("./codes") > 0)
        {
            return 1;
        }
    }
    if (filepath_provided_flag && !target_params)
    {
        Codebook codebook = load_codebook_from_file(seed_filepath);
        SBSTResult res = direct_seed_improve(&codebook);
        print_result(res);

        free(codebook.words);
    }
    if (filepath_provided_flag && target_params)
    {
        int target_n, target_d, target_w, target_s;
        int matched = sscanf(target_params, "%d,%d,%d,%d", &target_n, &target_d, &target_w, &target_s);

        if (matched != 4)
        {
            fprintf(stderr, "Failed to --target string: %s.\n", target_params);
            return 1;
        }

        Codebook neighbor = load_codebook_from_file(seed_filepath);
        SBSTResult res = neighbor_seed_improve(&neighbor, target_n, target_d, target_w, target_s);
        print_result(res);

        free(neighbor.words);
    }

    return 0;
}
