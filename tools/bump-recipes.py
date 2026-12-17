#!/usr/bin/env python3
#  Sonia.one framework (c) by Alexander A Pototskiy
#  Sonia.one is licensed under the terms of the Open Source GPL 3.0 license.

# The next published otok recipes of sonia-prime, for .github/workflows/publish.yml. The recipes are edited in recipe/ of
# main; the published ones, with their [recipe] version and revision and [source] commit, are kept on the branch
# otok-recipes, which the index's entries name.
#
#   bump-recipes.py next --published DIR --recipes DIR --version-file FILE --commit SHA --out DIR
#
# --published: the recipes as last published (recipe/ of otok-recipes); --recipes: those of main at SHA, the commit
# pushed; --out: where the next recipes are written, every directory of --recipes with its fields set.
#
# A new version when the library changed since the published commit (LIBRARY_PATHS below, compared with git) or when
# VERSION changed: VERSION holds MAJOR.MINOR; unchanged, the published PATCH is raised by one, changed, the version is
# VERSION.0; every recipe at SHA with revision 1. Otherwise a new revision of each recipe that changed (any of its
# files, its recipe.toml compared without the three fields), at the published version and commit; the others as they
# were published.
#
# Prints, and appends to $GITHUB_OUTPUT when set: version, commit (the source commit of the recipes), bump (true when
# anything changed), release (true for a new version: the commit is tagged v<version>), message (for the commit).
import argparse
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

# what sonia-prime's recipes build and ship: the sources and headers (lexertl14 among them), the license file
LIBRARY_PATHS = ['sonia', 'agnostic', 'applied', 'third_party/lexertl14', 'build_config.hpp', 'LICENSE']

SECTION = re.compile(r'^\s*\[([^\[\]]+)\]\s*(#.*)?$')
FIELDS = {
    ('recipe', 'version'): re.compile(r'^(\s*version\s*=\s*)"([^"]*)"(.*)$'),
    ('recipe', 'revision'): re.compile(r'^(\s*revision\s*=\s*)(\d+)(.*)$'),
    ('source', 'commit'): re.compile(r'^(\s*commit\s*=\s*)"([^"]*)"(.*)$'),
}
SEMVER = re.compile(r'^(\d+)\.(\d+)\.(\d+)$')
BASE = re.compile(r'^(\d+)\.(\d+)$')
SHA = re.compile(r'^[0-9a-f]{40}$')


def fail(message):
    print(f'bump-recipes.py: {message}', file=sys.stderr)
    sys.exit(1)


def recipes_in(directory):
    """The recipe directories under `directory` by name: those with a recipe.toml."""
    return {p.parent.name: p.parent for p in sorted(Path(directory).glob('*/recipe.toml'))}


def read_fields(path, text):
    found = {}
    section = None
    for line in text.splitlines():
        if m := SECTION.match(line):
            section = m.group(1).strip()
            continue
        for (sec, key), pattern in FIELDS.items():
            if sec == section and (m := pattern.match(line)):
                if (sec, key) in found:
                    fail(f"{path}: '{key}' twice in [{sec}]")
                found[(sec, key)] = m.group(2)
    for sec, key in FIELDS:
        if (sec, key) not in found:
            fail(f"{path}: no '{key}' in [{sec}]")
    return found


def with_fields(text, version, revision, commit):
    values = {('recipe', 'version'): f'"{version}"', ('recipe', 'revision'): str(revision),
              ('source', 'commit'): f'"{commit}"'}
    newline = '\r\n' if '\r\n' in text else '\n'
    lines = text.split(newline)
    section = None
    for i, line in enumerate(lines):
        if m := SECTION.match(line):
            section = m.group(1).strip()
            continue
        for (sec, key), pattern in FIELDS.items():
            if sec == section and (m := pattern.match(line)):
                lines[i] = f'{m.group(1)}{values[(sec, key)]}{m.group(3)}'
    return newline.join(lines)


def files_of(directory):
    """The files of a recipe directory, relative path -> bytes, recipe.toml aside."""
    root = Path(directory)
    return {p.relative_to(root).as_posix(): p.read_bytes()
            for p in sorted(root.rglob('*')) if p.is_file() and p.relative_to(root).as_posix() != 'recipe.toml'}


def version_key(version):
    return tuple(int(x) for x in SEMVER.match(version).groups())


def library_changed(since, commit):
    """Whether LIBRARY_PATHS differ between the commits; true when `since` is not an ancestor of `commit`."""
    ancestor = subprocess.run(['git', 'merge-base', '--is-ancestor', since, commit], capture_output=True)
    if ancestor.returncode != 0:
        return True
    diff = subprocess.run(['git', 'diff', '--quiet', since, commit, '--', *LIBRARY_PATHS])
    if diff.returncode not in (0, 1):
        fail(f'git diff {since} {commit} failed')
    return diff.returncode == 1


def output(**values):
    text = ''.join(f'{k}={v}\n' for k, v in values.items())
    sys.stdout.write(text)
    if out := os.environ.get('GITHUB_OUTPUT'):
        with open(out, 'a', encoding='utf-8') as f:
            f.write(text)


def next_recipes(args):
    if not SHA.match(args.commit):
        fail(f"'{args.commit}' is not a full commit hash")
    base = Path(args.version_file).read_text(encoding='utf-8').strip()
    b = BASE.match(base)
    if not b:
        fail(f"{args.version_file} holds '{base}', not MAJOR.MINOR")
    base_key = (int(b.group(1)), int(b.group(2)))

    published = {}
    for name, directory in recipes_in(args.published).items():
        text = (directory / 'recipe.toml').read_text(encoding='utf-8')
        published[name] = (directory, text, read_fields(directory / 'recipe.toml', text))
    if not published:
        fail(f"no published recipes in '{args.published}'")
    versions = {f[('recipe', 'version')] for _, _, f in published.values()}
    commits = {f[('source', 'commit')] for _, _, f in published.values()}
    if len(versions) != 1 or len(commits) != 1:
        fail(f'the published recipes have more than one version or commit: {sorted(versions)}, {sorted(commits)}')
    version, commit = versions.pop(), commits.pop()
    if not SEMVER.match(version):
        fail(f"the published version '{version}' is not MAJOR.MINOR.PATCH")

    current = recipes_in(args.recipes)
    if not current:
        fail(f"no recipes in '{args.recipes}'")
    texts = {}
    for name, directory in current.items():
        texts[name] = (directory / 'recipe.toml').read_text(encoding='utf-8')
        read_fields(directory / 'recipe.toml', texts[name])

    major, minor, patch = version_key(version)
    if base_key < (major, minor):
        fail(f"{args.version_file} holds {base}, older than the published version {version}")
    changed_library = library_changed(commit, args.commit)
    if changed_library or base_key != (major, minor):
        new = f'{major}.{minor}.{patch + 1}' if base_key == (major, minor) else f'{base_key[0]}.{base_key[1]}.0'
        revisions = {name: 1 for name in current}
        why = 'the library changed' if changed_library else f'VERSION {base}'
        result = dict(version=new, commit=args.commit, bump='true', release='true',
                      message=f'sonia-prime {new}: recipes at {args.commit[:12]} ({why})')
    else:
        revisions = {}
        revised = []
        for name, directory in current.items():
            if name in published:
                p_dir, p_text, p_fields = published[name]
                p_revision = int(p_fields[('recipe', 'revision')])
                same = (with_fields(texts[name], version, p_revision, commit) == p_text
                        and files_of(directory) == files_of(p_dir))
                revisions[name] = p_revision if same else p_revision + 1
            else:
                same = False
                revisions[name] = 1
            if not same:
                revised.append(f'{name} r{revisions[name]}')
        removed = sorted(set(published) - set(current))
        bump = bool(revised or removed)
        what = ', '.join(revised + [f'{name} removed' for name in removed]) or 'nothing'
        result = dict(version=version, commit=commit, bump='true' if bump else 'false', release='false',
                      message=f'sonia-prime {version}: recipes revised ({what})')

    out = Path(args.out)
    if out.exists():
        shutil.rmtree(out)
    for name, directory in current.items():
        shutil.copytree(directory, out / name)
        text = with_fields(texts[name], result['version'], revisions[name], result['commit'])
        (out / name / 'recipe.toml').write_bytes(text.encode('utf-8'))
    output(**result)


def main():
    parser = argparse.ArgumentParser(description='The next published otok recipes of sonia-prime.')
    sub = parser.add_subparsers(dest='command', required=True)
    n = sub.add_parser('next')
    n.add_argument('--published', required=True)
    n.add_argument('--recipes', required=True)
    n.add_argument('--version-file', required=True)
    n.add_argument('--commit', required=True)
    n.add_argument('--out', required=True)
    args = parser.parse_args()
    next_recipes(args)


if __name__ == '__main__':
    main()
