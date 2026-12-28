"""Create GitLab copies of new GitHub commits in the runner's bare repository."""
import json
import os
import re
import subprocess
import sys
from urllib.request import Request, urlopen


def git(*args, data=None):
    return subprocess.run(["git", *args], input=data, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, check=True).stdout


def line(*args):
    return git(*args).decode("ascii").strip()


def github_users(sha):
    url = f"https://api.github.com/repos/{os.environ['GITHUB_REPOSITORY']}/commits/{sha}"
    req = Request(url, headers={"Authorization": "Bearer " + os.environ["GH_TOKEN"]})
    with urlopen(req, timeout=25) as response:
        info = json.load(response)
    if info["sha"] != sha:
        raise ValueError("Unexpected commit")
    return info["author"] or {}, info["committer"] or {}


def identities(raw):
    users = json.loads(raw)
    if not isinstance(users, dict) or not users:
        raise ValueError("Missing mappings")
    for account, pair in users.items():
        name, email = pair
        if (not account.isdecimal() or not name.strip()
                or re.search(r"[\x00-\x1f<>]", name)
                or not re.fullmatch(r"[0-9]+@gitlab\.com", email)):
            raise ValueError("Invalid mapping")
    return users


def copy_commit(sha, parents, users, lookup):
    raw = git("cat-file", "commit", sha)
    header, message = raw.split(b"\n\n", 1)
    # Keep multiline headers intact. A signature cannot authenticate a new object.
    fields = re.split(rb"\n(?! )", header)
    roles = {}
    if len(parents) <= 1:
        author, committer = lookup(sha)
        roles[b"author"] = users.get(str(author.get("id")))
        roles[b"committer"] = users.get(str(committer.get("id")))
        # GitHub's web editor commits on behalf of the author. Never do this
        # for PR merges or attribute a multi-author squash to one person.
        if committer.get("login") == "web-flow" and not re.search(
                rb"(?im)^co-authored-by:", message):
            roles[b"committer"] = roles[b"author"]

    mapped = iter(parents)
    updated = []
    for field in fields:
        key = field.split(b" ", 1)[0]
        if key == b"parent":
            field = b"parent " + next(mapped).encode("ascii")
        elif roles.get(key):
            name, email = roles[key]
            field = key + f" {name} <{email}> ".encode() + field.rsplit(b"> ", 1)[1]
        updated.append(field)
    if fields == updated:
        return sha, False
    clean = [f for f in updated if not f.startswith((b"gpgsig ", b"gpgsig-sha256 ", b"mergetag "))]
    content = b"\n".join(clean) + b"\n\n" + message
    oid = git("hash-object", "-t", "commit", "-w", "--stdin", data=content)
    return oid.decode().strip(), any(roles.values())


def previous_copies():
    # The sync merge's second parent is the published copy. Pair its ancestors
    # with the original DAG so a long-lived topic branch rejoins correctly.
    marker = line("log", "target", "--first-parent", "--merges", "-1",
                  "--grep=^Sync GitHub main at [0-9a-f]\\{40\\} into GitLab master$",
                  "--format=%P %s")
    if not marker:
        git("merge-base", "source", "target")
        return [], {}
    match = re.fullmatch(r"[0-9a-f]{40} ([0-9a-f]{40}) Sync GitHub main at "
                         r"([0-9a-f]{40}) into GitLab master", marker)
    if not match:
        raise ValueError("Invalid sync marker")
    second, base = match.groups()
    git("merge-base", "--is-ancestor", base, "source")
    copies = {}
    pending = [(base, second)]
    while pending:
        original, copy = pending.pop()
        if original == copy or original in copies:
            continue
        tree, *parents = line("show", "-s", "--format=%T %P", original).split()
        other, *mapped = line("show", "-s", "--format=%T %P", copy).split()
        if tree != other or len(parents) != len(mapped):
            raise ValueError("Unexpected sync history")
        copies[original] = copy
        pending.extend(zip(parents, mapped))
    return [base], copies


def sync(users, lookup=github_users):
    base, copies = previous_copies()
    new = line("rev-list", "--topo-order", "--reverse", "--parents", "source",
               "--not", "target", *base).splitlines()
    if not new:
        return None, 0
    count = 0
    for row in new:
        sha, *parents = row.split()
        mapped = [copies.get(parent, parent) for parent in parents]
        copies[sha], changed = copy_commit(sha, mapped, users, lookup)
        count += changed
    source = line("rev-parse", "source")
    tip = copies[source]
    if line("rev-parse", tip + "^{tree}") != line("rev-parse", "source^{tree}"):
        raise ValueError("Tree mismatch")
    tree = line("merge-tree", "--write-tree", "target", tip)
    commit = line("commit-tree", tree, "-p", "target", "-p", tip, "-m",
                  f"Sync GitHub main at {source} into GitLab master")
    return commit, count


if __name__ == "__main__":
    try:
        result, count = sync(identities(os.environ.pop("IDENTITY_MAP")))
        print(f"Mapped {count} new non-merge commits.", file=sys.stderr)
        print(result or "")
    except Exception:
        sys.exit("::error::Cannot map or merge commits. Check account settings, GitHub API, history and conflicts.")
