# Contributing

Thanks for contributing to **Plugin Builder Next Gen**.

The full guide is available in both languages:

- **English:** [docs/en/contributing.md](docs/en/contributing.md)
- **Français :** [docs/fr/contributing.md](docs/fr/contributing.md)

## Quick checklist

1. Read the [architecture](docs/en/architecture.md) and
   [backend](docs/en/backend.md) pages.
2. Keep changes focused and consistent with the existing code style.
3. Add **bilingual (EN/FR)** comments for every new class, function, property and
   non-trivial variable.
4. Add or update a Qt Test for backend changes.
5. Build and test:

   ```powershell
   cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
   ctest --test-dir .\PluginBuilderNextGenApp-Debug --output-on-failure
   ```

6. Update both `docs/en` and `docs/fr` when behaviour or configuration changes.
7. Do not commit build directories, generated QDS artefacts or IDE state.

By contributing, you agree that your contribution is licensed under the MIT
License (see [LICENSE](LICENSE)).
