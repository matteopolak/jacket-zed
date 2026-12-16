# jacket-zed

A [Zed](https://zed.dev) extension for Jai, backed by the [`jailsp`](https://github.com/matteopolak/jacket) language server.

- `extension.toml`, `src/lib.rs`: the extension (Rust, built to wasm). It starts `jailsp --stdio`, from `lsp.jailsp.binary.path` in Zed's settings or from `PATH`.
- `languages/jai/`: the language settings and the highlight, indent, bracket, outline, text-object and injection queries.
- `grammar/`: the Tree-sitter grammar. `grammar/src/parser.c` is generated and committed, because Zed builds the grammar from this repository without running `tree-sitter generate`.

Install steps and settings are in jacket's [Zed page](https://github.com/matteopolak/jacket/blob/main/docs/tools/zed-extension.md).
