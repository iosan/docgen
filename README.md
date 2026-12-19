# ![DocGen Application Screenshot](doc/images/docgen_ss.png)

# DocGen

A modern C++/GTK3 document generator with hierarchical section management, Markdown/AsciiDoc export, and live HTML preview.

## Features
- Outline with three headline levels; sections move together with their subsections
- Text editor for sections, next to the preview
- Undo, keyboard shortcuts, and adding files by drag and drop
- Markdown and AsciiDoc export
- Live preview of the exported Markdown (WebKit2GTK)
- Robust test suite (GoogleTest)
- Coverage reporting (lcov/genhtml)
- Easy dependency installation script

## Quick Start
On Ubuntu, install Git and Make first if you do not have them:

```bash
sudo apt-get install -y git make
```

Then, in the project folder:

```bash
make install-deps   # Ubuntu: install the required packages
make run            # build and start DocGen
make test           # run the tests
make coverage       # create build/cov/coverage/index.html
```

`make help` lists all commands.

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
[MIT](LICENSE). The bundled MD4C library has its own [MIT license](lib/md4c/LICENSE.md).

---
New to DocGen? Start with the [User Guide](doc/USER_GUIDE.md).
