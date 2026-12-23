#!/usr/bin/env python3
"""Merges changes from Xenia Canary into the current branch.

  git fetch upstream
  merge.py [ref]        upstream/canary_experimental by default.

XWK has other names for the folders, files and identifiers of Xenia Canary, so a
plain "git merge" would conflict almost everywhere. This applies rename.py to both
versions of Xenia Canary, the one already merged and the new one, and merges the
difference. What is left are real conflicts, solved as in any other merge.
"""

import os
import subprocess
import sys
import tempfile

from rename import ROOT, rename_tree


def git(*args, cwd=ROOT):
    return subprocess.run(["git", *args], cwd=cwd, check=True, stdout=subprocess.PIPE,
                          text=True, encoding="utf-8").stdout.strip()


def commit(tree, message, *parents):
    options = [option for parent in parents for option in ("-p", parent)]
    return git("commit-tree", tree, *options, "-m", message)


def main():
    if git("status", "--porcelain", "--untracked-files=no"):
        sys.exit("Commit or stash the changes first.")
    name = sys.argv[1] if len(sys.argv) > 1 else "upstream/canary_experimental"
    new = git("rev-parse", name + "^{commit}")
    old = git("merge-base", "HEAD", new)
    if old == new:
        print("Nothing new to merge.")
        return 0

    with tempfile.TemporaryDirectory() as folder:
        worktree = os.path.join(folder, "xwk")
        git("worktree", "add", "--detach", "--no-checkout", worktree, old)
        try:
            trees = []
            for version in (old, new):
                git("checkout", "--quiet", "--force", "--detach", version, cwd=worktree)
                rename_tree(worktree)
                git("add", "--all", cwd=worktree)
                trees.append(git("write-tree", cwd=worktree))
        finally:
            git("worktree", "remove", "--force", worktree)

    old_renamed = commit(trees[0], f"Xenia Canary {old[:9]} with the names of XWK", old)
    new_renamed = commit(trees[1], f"Xenia Canary {new[:9]} with the names of XWK",
                         old_renamed, new)
    # Same files as before: only tells git that the renamed old version is
    # already here, so that the merge starts from it.
    joined = commit(git("rev-parse", "HEAD^{tree}"),
                    f"chore: join the renamed Xenia Canary {old[:9]}", "HEAD", old_renamed)
    git("merge", "--ff-only", "--quiet", joined)
    return subprocess.run(["git", "merge", new_renamed, "-m",
                           f"chore: merge Xenia Canary {new[:9]}"], cwd=ROOT).returncode


if __name__ == "__main__":
    sys.exit(main())
