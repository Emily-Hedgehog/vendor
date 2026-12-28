import subprocess
import os
import tempfile
import unittest

from gitlab_sync import git, identities, line, sync


class SyncTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.addCleanup(os.chdir, os.getcwd())
        os.chdir(folder.name)
        git("init", "--bare", "-q")
        git("config", "user.name", "CI")
        git("config", "user.email", "ci@example.org")
        self.users = identities('{"1": ["Member", "123@gitlab.com"]}')
        self.root = line("commit-tree", git("mktree", data=b"").decode().strip(), "-m", "initial")
        self.target = self.commit("private change", self.root, filename="private")
        git("update-ref", "refs/heads/target", self.target)

    def commit(self, message, *parents, filename="file"):
        blob = git("hash-object", "-w", "--stdin", data=message.encode()).strip()
        tree = git("mktree", data=b"100644 blob " + blob + b"\t" + filename.encode() + b"\n")
        args = [flag for parent in parents for flag in ("-p", parent)]
        return line("commit-tree", tree.decode().strip(), *args, "-m", message)

    def publish(self, tip, author=1, committer=1):
        git("update-ref", "refs/heads/source", tip)
        def lookup(sha):
            return {"id": author}, {"id": committer, "login": committer}
        result, count = sync(self.users, lookup)
        if result:
            git("merge-base", "--is-ancestor", "target", result)
            git("update-ref", "refs/heads/target", result)
        return result, count

    def test_incremental_branch_and_rerun(self):
        a = self.commit("first", self.root)
        first, count = self.publish(a)
        self.assertEqual(count, 1)
        self.assertEqual(line("show", "-s", "--format=%ae %ce", first + "^2"),
                         "123@gitlab.com 123@gitlab.com")
        self.assertEqual(line("show", first + ":private"), "private change")
        self.assertEqual(self.publish(a), (None, 0))
        b = self.commit("second", a)
        self.publish(b)
        side = self.commit("side", a)
        merge = self.commit("merge", b, side)
        final, count = self.publish(merge)
        self.assertEqual(count, 1)
        self.assertEqual(line("rev-parse", final + "^2^2^"), line("rev-parse", first + "^2"))
        self.assertEqual(line("show", "-s", "--format=%ce", final + "^2"), "ci@example.org")
        self.assertEqual(self.publish(merge), (None, 0))

    def test_unknown_committer_and_web_editor(self):
        a = self.commit("unknown", self.root)
        result, count = self.publish(a, 2, 3)
        self.assertEqual(count, 0)
        self.assertEqual(line("rev-parse", result + "^2"), a)
        b = self.commit("edit", a)
        second, count = self.publish(b, 1, "web-flow")
        self.assertEqual(line("show", "-s", "--format=%ce", second + "^2"), "123@gitlab.com")
        third, _ = self.publish(self.commit("other", b), 1, 2)
        self.assertEqual(line("show", "-s", "--format=%ce", third + "^2"), "ci@example.org")

    def test_conflict_stops_sync(self):
        with self.assertRaises(subprocess.CalledProcessError):
            self.publish(self.commit("incompatible", self.root, filename="private"))
        self.assertEqual(line("rev-parse", "target"), self.target)

    def test_invalid_mapping(self):
        with self.assertRaises(ValueError):
            identities('{"1": ["bad\\nname", "123@gitlab.com"]}')


if __name__ == "__main__":
    unittest.main()
