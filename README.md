# Constant-weight codes from seeded bit-swap tabu search

Binary constant-weight codes establishing new lower bounds on `A(n,d,w)`, found by warm-starting Rosin's bit-swap tabu search ([arXiv:2603.00174](https://arxiv.org/abs/2603.00174)) from existing codes ([Bounds for binary constant weight codes](https://aeb.win.tue.nl/codes/Andw.html)).

## Codes

`codes/{n}_{d}_{w}_{M}.txt` indicates a code of `M` words of length `n`, Hamming distance `d`, and weight `w`. Each code file is formatted as line separated `n`-bit strings.

## Search

The provided `Makefile` uses `gcc` with `c11`. Running `make` in the repository directory will build `./bin/sbst` which has the following options:

```
Usage: sbst [OPTIONS]

Options:
  --seed <seed_filepath>
        Improve a seed with existing parameters

  --target <n,d,w,s>
        Specify parameters (n,d,w) and target size s

  --rng-seed <r>
        Specify srand seed as unsigned int

  --verify-all
        Verify that all certificates in ./codes are valid
```

## License

MIT. `src/bit_swap_tabu.c` is derived from [CWBC](https://github.com/Constructive-Codes/CWBC/) by Christopher D. Rosin, also under MIT.

The code certificates in `codes/` are public domain under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
