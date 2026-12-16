# hexedit

Small interactive hexadecimal editor that never overwrites a source file without confirmation.

## Features

- Load files
- navigate byte offsets
- edit bytes
- search
- undo
- save-as
- explicit overwrite confirmation.

## Requirements

C++17 compiler and CMake 3.16+.

## Installation

```sh
cmake -S . -B build
cmake --build build
```

## Usage

```sh
hexedit --help
hexedit <file>
```

## License

MIT. See [LICENSE](LICENSE).

## Author

Astafofo: [GitHub](https://github.com/astafofo)
