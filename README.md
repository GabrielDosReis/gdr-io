# GDR I/O

[![CI](https://github.com/GabrielDosReis/gdr-io/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/GabrielDosReis/gdr-io/actions/workflows/ci.yml)

GDR I/O is a contemporary C++ library of I/O facilities. Its current component, `GDR.IO.File`, provides read-only, zero-copy access to regular-file contents.

The file is memory-mapped for the lifetime of the object. The mapping is not a snapshot: callers must prevent the backing file from being modified or truncated while it is in use. Construction reports access, file-type, and mapping failures with `AccessError`, `RegularFileError`, and `FileMappingError`.

```cpp
import std;
import GDR.IO.File;

int main()
{
    const gdr::io::FileContents file{"config.yaml"};
    const auto bytes = file.bytes();  // a byte span over the contents
}
```

## Build

Requires CMake 4.5 or newer, a C++23 toolchain with native `import std` support, and a Ninja generator.

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

[GitHub Actions CI](./.github/workflows/ci.yml) builds and tests on Windows, Linux, and macOS with the latest stable CMake from Kitware. The Windows job uses the latest Visual Studio Insiders Build Tools.

## Use as a package

The install exports `gdr::io::file` and the module interface sources. Consumers build the module with their own toolchain; compiler-specific module artifacts are not installed.

```cmake
find_package(gdr-io-file CONFIG REQUIRED)
target_link_libraries(my-target PRIVATE gdr::io::file)
```

## License

This project is distributed under the 3-Clause BSD License; see [LICENSE](./LICENSE).
