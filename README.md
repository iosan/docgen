# ![DocGen Application Screenshot](doc/images/docgen_ss.png)

# DocGen

A modern C++/GTK3 document generator with hierarchical section management, Markdown/AsciiDoc export, and live HTML preview.

## Features
- Hierarchical document structure (I, II, III headline levels)
- Modern GTK3 UI with green-toned headline levels
- Markdown and AsciiDoc export
- Live preview of the exported Markdown (WebKit2GTK)
- Robust test suite (GoogleTest)
- Coverage reporting (lcov/genhtml)
- Easy dependency installation script

## Quick Start
1. **Install dependencies:**
   ```bash
   ./resources/install_deps.sh
   ```
2. **Build the project:**
   ```bash
   mkdir build && cd build
   cmake -DCMAKE_BUILD_TYPE=Coverage ..
   make
   ```
3. **Run tests:**
   ```bash
   make test
   ```
4. **Generate coverage report:**
   ```bash
   make coverage
   # Open build/coverage/index.html in your browser
   ```

## Project Structure
- `app/include/` — Core headers
- `app/src/` — Source files
- `resources/` — Scripts and assets
- `doc/` — Documentation and diagrams
- `lib/` — External libraries (see lib/README.md)
- `examples/` — Example documents
- `tests/` — Test suite

## Documentation
- [User Guide](doc/USER_GUIDE.md): create, save and export a document
- [File Format](doc/FILE_FORMAT.md): how `.docgenset` files are structured
- [Development Guide](doc/DEVELOPMENT.md): build, test and change DocGen
- [Architecture](doc/ARCHITECTURE.md): classes and how they work together
- [Changelog](CHANGELOG.md): what changed
- Example: [section set](examples/example_set1.docgenset) and its [Markdown export](examples/example_set1.md)

## Contributing
Pull requests are welcome! Please ensure all tests pass and coverage is above 70%.

## License
MIT

---
New to DocGen? Start with the [User Guide](doc/USER_GUIDE.md).
