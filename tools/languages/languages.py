#!/usr/bin/env python3
"""Creates, updates and checks the language files of the interface.

  languages.py update [id]   Adds the new texts of the code to a language (or to
                             all of them), empty, and removes the old ones. The
                             file is created if there's none. Translations are
                             kept.
  languages.py check         Reports texts without a translation, texts that
                             aren't in the code anymore, and translations with
                             other {} fields. Fails if there's any.

See docs/languages.md.
"""

import os
import re
import sys
import tomllib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCES = os.path.join(ROOT, "src", "xenia")
LANGUAGES = os.path.join(ROOT, "assets", "languages")

# Between the i18n-begin and i18n-end marks, the texts that aren't for people:
# names and values of options, numbers, formats, country codes.
NOT_TEXT = re.compile(r"[a-z0-9_:,.*\-]*|[0-9.]+x|%.*|[A-Z]{1,2}|[^A-Za-z]*")

# Names, that are the same in every language. They can be translated anyway.
NAMES = {
    "AMD CAS", "AMD FSR 1.0", "Direct3D 12", "Discord", "Dolby Digital",
    "Dolby Pro Logic", "FBO", "FSI", "FXAA", "HDMI", "Kinect", "Kinect 360",
    "NTSC", "NTSC-J", "PAL", "PAL 50 Hz", "ROV", "RTV", "SDL", "VGA", "VSync",
    "Vulkan", "XAudio2", "XInput", "XNA", "Bilinear",
    "Ctrl+O", "Ctrl+,", "Num *", "Num -", "Num +",
    "F1", "F2", "F4", "F5", "F6", "F9", "F11", "F12",
}

TOKEN = re.compile(
    r'//[^\n]*|/\*.*?\*/|#[^\n]*|"(?:[^"\\\n]|\\.)*"|'
    r"'(?:[^'\\\n]|\\.)*'|[A-Za-z_]\w*|\S", re.DOTALL)
CALLS = {"Tr", "TrMark", "TrFormat"}
ESCAPES = {"n": "\n", "t": "\t", '"': '"', "'": "'", "\\": "\\"}


def unescape(literal):
    return re.sub(r"\\(.)", lambda m: ESCAPES[m[1]], literal[1:-1])


def texts_in_file(path):
    with open(path, encoding="utf-8") as file:
        source = file.read()
    if "i18n-begin" not in source and not re.search(r"\bTr(Mark|Format)?\(", source):
        return
    tokens = []
    for match in TOKEN.finditer(source):
        token = match[0]
        if token.startswith("//"):
            if token.strip() in ("// i18n-begin", "// i18n-end"):
                tokens.append(token.strip()[3:])
        elif not token.startswith(("/*", "#")):
            tokens.append(token)
    marked = False
    index = 0
    while index < len(tokens):
        token = tokens[index]
        if token in ("i18n-begin", "i18n-end"):
            marked = token == "i18n-begin"
        elif token.startswith('"'):
            start = index
            while index + 1 < len(tokens) and tokens[index + 1].startswith('"'):
                index += 1
            is_call = start >= 2 and tokens[start - 1] == "(" and tokens[start - 2] in CALLS
            before = tokens[start - 1] if start else ""
            after = tokens[index + 1] if index + 1 < len(tokens) else ""
            # Joined with a macro: addresses, the version.
            joined = re.match(r"XE_|XWK_", before) or re.match(r"XE_|XWK_", after)
            text = "".join(unescape(part) for part in tokens[start:index + 1])
            if is_call or (marked and not joined and not NOT_TEXT.fullmatch(text)
                           and re.search("[A-Za-z]", re.sub(r"\{.*?\}", "", text))):
                yield text
        index += 1


def texts_in_code():
    """The texts in the order of the files, by file."""
    seen = set()
    result = []
    for folder, folders, files in os.walk(SOURCES):
        folders.sort()
        for name in sorted(files):
            if not name.endswith((".cc", ".h")) or name.startswith("i18n"):
                continue
            path = os.path.join(folder, name)
            texts = []
            for text in texts_in_file(path):
                if text not in seen and text not in NAMES:
                    seen.add(text)
                    texts.append(text)
            if texts:
                result.append((os.path.relpath(path, ROOT).replace(os.sep, "/"), texts))
    return result


def quote(text):
    return '"%s"' % (text.replace("\\", "\\\\").replace('"', '\\"')
                     .replace("\n", "\\n").replace("\t", "\\t"))


def load(path):
    with open(path, "rb") as file:
        return tomllib.load(file)


def update(language):
    path = os.path.join(LANGUAGES, language + ".toml")
    data = load(path) if os.path.exists(path) else {}
    info = data.get("language", {})
    strings = data.get("strings", {})
    fonts = ", ".join(quote(font) for font in info.get("fonts", []))
    lines = [
        "# Texts of the XWK interface. How to translate: docs/languages.md",
        "",
        "[language]",
        "# In the language itself.",
        "name = " + quote(info.get("name", language)),
    ]
    if fonts:
        lines += ["# With the characters that the default fonts don't have.",
                  "fonts = [%s]" % fonts]
    lines += ["", "[strings]"]
    known = set()
    for source, texts in texts_in_code():
        lines += ["", "# " + source]
        for text in texts:
            known.add(text)
            lines.append("%s = %s" % (quote(text), quote(strings.get(text, ""))))
    names = [name for name in strings if name in NAMES]
    if names:
        lines += ["", "# Names"]
        lines += ["%s = %s" % (quote(name), quote(strings[name])) for name in names]
    for text in strings:
        if text not in known and text not in NAMES and strings[text]:
            print("%s: removed %s = %s" % (language, quote(text), quote(strings[text])))
    os.makedirs(LANGUAGES, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as file:
        file.write("\n".join(lines) + "\n")
    missing = sum(not strings.get(text) for text in known)
    print("%s: %d texts, %d to translate" % (language, len(known), missing))


def fields(text):
    """The {} fields; the format of each may change, as in dates."""
    return sorted(re.findall(r"\{(\d*)", text.replace("{{", "")))


def check(language):
    strings = load(os.path.join(LANGUAGES, language + ".toml")).get("strings", {})
    known = {text for _, texts in texts_in_code() for text in texts}
    problems = 0
    for text in known:
        if not strings.get(text):
            print("%s: not translated: %s" % (language, quote(text)))
            problems += 1
    for text, translation in strings.items():
        if text not in known and text not in NAMES:
            print("%s: not in the code: %s" % (language, quote(text)))
            problems += 1
        elif translation and fields(text) != fields(translation):
            print("%s: other {} fields: %s" % (language, quote(translation)))
            problems += 1
    print("%s: %d problems" % (language, problems))
    return problems


def main():
    arguments = sys.argv[1:]
    if not arguments or arguments[0] not in ("update", "check"):
        sys.exit(__doc__)
    existing = sorted(name[:-5] for name in os.listdir(LANGUAGES)
                      if name.endswith(".toml")) if os.path.isdir(LANGUAGES) else []
    chosen = arguments[1:] or existing
    if arguments[0] == "update":
        for language in chosen:
            update(language)
    elif sum([check(language) for language in chosen]):
        sys.exit(1)


if __name__ == "__main__":
    main()
