# Languages of the interface

The texts in the code are in English. Each other language is one file in
[`assets/languages`](../assets/languages), like `pt-BR.toml`, that is built into the
executable. No code changes are needed to add one: it shows up in
**Settings > General > Interface language**.

The first time XWK starts, it uses the language of the system, or English if there is no file for
it. Another region of the same language is used if there is no exact one (`pt-BR` for `pt-PT`).

## Add a language

1. Create the file with all the texts, for example for German:

   ```powershell
   python tools/languages/languages.py update de
   ```

2. In `assets/languages/de.toml`, set `name` to the name of the language in the language itself
   (`Deutsch`) and write the translations after each `=`. Texts left empty show in English.
   - Keep the `{}` fields, in the same order. What is after the `:` is the format, and may
     change, as in dates: `{:%Y-%m-%d}` can be `{:%d.%m.%Y}`.
   - `\n` is a new line.
3. Check it, then build:

   ```powershell
   python tools/languages/languages.py check de
   ```

To try a file without building, put it in the `languages` folder inside the folder with the
settings of XWK, and start XWK again. Files there add languages, or replace the texts of the
ones in the executable.

The default fonts have Latin, Cyrillic, Greek and Japanese characters. For others, name the font
files (Windows) or font families (Linux) to add, in the `[language]` section:

```toml
fonts = ["malgun.ttf"]
```

Languages written from right to left, and scripts that join or reorder letters, like Arabic and
Hindi, aren't drawn correctly by the interface library.

## Texts in the code

- `Tr("Text")` gives the text in the current language, and `TrFormat("Name: {}", name)` is
  `fmt::format` with a translated format ([`i18n.h`](../src/xenia/base/i18n.h)).
- Lists of texts that are translated later go between `// i18n-begin` and `// i18n-end`
  comments, or in `TrMark("Text")`. The settings pages are inside these marks: a new option only
  needs its English texts.
- After changing texts, run `python tools/languages/languages.py update`. It adds the new texts to
  every language, empty, keeps the translations and removes the texts that are gone.

Not translated: the log, the crash window, the messages about the Xbox Marketplace, and the names
and descriptions of the config file in **All options**.
