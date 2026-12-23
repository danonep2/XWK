#!/usr/bin/env python3
"""Merges changes from Xenia Canary into the current branch.

  git fetch upstream
  merge.py [ref]        upstream/canary_experimental by default.

XWK keeps the code of Xenia Canary under its own name: src/xwk, xwk-* targets,
XWK_* macros. A plain "git merge" would conflict almost everywhere, so this first
renames both versions of Xenia Canary, the one already merged and the new one, and
merges the difference. What is left are real conflicts, solved as in any merge.

Not renamed: license headers, credits, web addresses and comments that talk about
Xenia. The code of XWK was renamed with these rules, so don't change them alone.
"""

import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
REF = "refs/xwk/renamed-upstream"

# Other projects, except for the files that XWK has in them.
SKIPPED = re.compile(rb"third_party/(?!CMakeLists\.txt$|mspack/|ffmpeg-xenia/)|LICENSE$")

# Kept: addresses and names of the original project, and the old config name.
NAMES = re.compile(rb"\S*xenia[-_](?:canary|project)\S*|\S*xenia\.jp\S*"
                   rb"|XENIA|xenia|Xenia(?=[A-Z])")
REPLACEMENTS = {b"XENIA": b"XWK", b"xenia": b"xwk", b"Xenia": b"Xwk"}


def rename(text):
    return NAMES.sub(lambda match: REPLACEMENTS.get(match[0], match[0]), text)


def git(*args, data=None):
    return subprocess.run(["git", *args], cwd=ROOT, check=True, input=data,
                          stdout=subprocess.PIPE).stdout


def git_line(*args):
    return git(*args).decode("utf-8").strip()


def read_blobs(ids):
    output = git("cat-file", "--batch", data=b"\n".join(ids) + b"\n")
    position = 0
    for blob in ids:
        end = output.index(b"\n", position)
        size = int(output[position:end].split()[2])
        yield blob, output[end + 1:end + 1 + size]
        position = end + size + 2


def renamed_commit(version, first_parent, *other_parents):
    """Commits the files of a version of Xenia Canary with the names of XWK."""
    files = []
    for entry in filter(None, git("ls-tree", "-r", "-z", version).split(b"\0")):
        info, path = entry.split(b"\t", 1)
        mode, kind, blob = info.split()
        files.append((mode, kind, blob, path))

    changed = {}
    ids = {blob for _, kind, blob, path in files
           if kind == b"blob" and not SKIPPED.match(path)}
    for blob, data in read_blobs(sorted(ids)):
        if b"\0" not in data:
            renamed = rename(data)
            if renamed != data:
                changed[blob] = renamed

    message = f"Xenia Canary {version[:9]} with the names of XWK".encode()
    stream = [b"commit %s\ncommitter %s\ndata %d\n%s\n" % (
        REF.encode(), git_line("var", "GIT_COMMITTER_IDENT").encode("utf-8"),
        len(message), message)]
    stream.append(b"from %s\n" % first_parent.encode())
    stream += [b"merge %s\n" % parent.encode() for parent in other_parents]
    stream.append(b"deleteall\n")
    for mode, kind, blob, path in files:
        skipped = kind != b"blob" or SKIPPED.match(path)
        new_path = path if skipped else rename(path)
        if not skipped and blob in changed:
            data = changed[blob]
            stream.append(b"M %s inline %s\ndata %d\n%s\n" % (mode, new_path, len(data), data))
        else:
            stream.append(b"M %s %s %s\n" % (mode, blob, new_path))
    git("fast-import", "--quiet", "--force", data=b"".join(stream))
    commit = git_line("rev-parse", REF)
    git("update-ref", "-d", REF)
    return commit


def main():
    if git("status", "--porcelain", "--untracked-files=no"):
        sys.exit("Commit or stash the changes first.")
    name = sys.argv[1] if len(sys.argv) > 1 else "upstream/canary_experimental"
    new = git_line("rev-parse", name + "^{commit}")
    old = git_line("merge-base", "HEAD", new)
    if old == new:
        print("Nothing new to merge.")
        return 0

    old_renamed = renamed_commit(old, old)
    new_renamed = renamed_commit(new, old_renamed, new)
    # Has the same files as HEAD: only tells git that the renamed old version is
    # already here, so that the merge starts from it.
    joined = git_line("commit-tree", "HEAD^{tree}", "-p", "HEAD", "-p", old_renamed,
                      "-m", f"chore: join the renamed Xenia Canary {old[:9]}")
    git("merge", "--ff-only", "--quiet", joined)
    return subprocess.run(["git", "merge", new_renamed, "-m",
                           f"chore: merge Xenia Canary {new[:9]}"], cwd=ROOT).returncode


if __name__ == "__main__":
    sys.exit(main())
