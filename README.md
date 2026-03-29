# Borealis NWN MDL Library

A C++23 static library for parsing and processing Neverwinter Nights (NWN) model files. Supports both binary and ASCII MDL formats, texture loading (TGA, DDS, PLT), material parsing, animation playback, and model decompilation back to ASCII.

## Dependencies

- **CMake** 3.20 or later
- **C++23 compiler** (GCC 13+, Clang 17+, or MSVC 19.36+)
- **GLM** (OpenGL Mathematics)
- **Doxygen** (optional, for generating API documentation)
- **clang-format** (optional, for code formatting)

### Debian / Ubuntu

```sh
sudo apt install cmake g++ libglm-dev doxygen clang-format
```

### RHEL / CentOS

```sh
sudo dnf install cmake gcc-c++ glm-devel doxygen clang-tools-extra
```

### Fedora

```sh
sudo dnf install cmake gcc-c++ glm-devel doxygen clang-tools-extra
```

## Building

Configure and build the library as a standalone project:

```sh
cmake -S . -B build
cmake --build build
```

To use as a subdirectory in another CMake project, add it with `add_subdirectory()` and link against the `borealis::nwn::mdl` target:

```cmake
add_subdirectory(libs/borealis_nwn_mdl)
target_link_libraries(your_target PRIVATE borealis::nwn::mdl)
```

## Documentation

Generate the Doxygen API documentation:

```sh
make docs
```

The output is written to `build_docs/docs/html/index.html`.

## Code Formatting

Reformat all source files in `src/` and `include/` using the project `.clang-format` configuration:

```sh
make reformat
```

## Usage

Include the convenience header to pull in the entire public API:

```cpp
#include <borealis/nwn/mdl/Mdl.hpp>
```

Load a model from raw MDL data:

```cpp
using namespace borealis::nwn::mdl;

auto result = Loader::load(mdlBytes, mdlxBytes);
if (result) {
    const Model& model = *result;
    // Process the model
}
```
