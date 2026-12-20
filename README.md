# snd2nes

Build with `make` after installing a C compiler, pkg-config, and libsndfile
development files. On Ubuntu install `pkg-config libsndfile1-dev`. On
macOS use `brew install pkgconf libsndfile`.

Run `make test` with Python 3. The tests generate their own PCM WAV files.

```sh
./snd2nes --output=sample.asm input.wav
./snd2nes --multi --output=samples.asm input.wav
```

The converter uses the first channel and emits assembly directives for
DMC sample data, padded to 64-byte boundaries. Use `--note-delta=0
--hertz-delta=0` for one bit per input frame. With no output filename,
the assembly goes to standard output.
