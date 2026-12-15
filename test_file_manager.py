#!/usr/bin/env python3
"""Automated tests for file_manager.c.

The tests compile the program, type menu input into it and check both the
screen output and what happened on disk. Each test uses its own temporary
folder, so your real files are never touched.

Run:  python3 test_file_manager.py
"""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

SOURCE = Path(__file__).resolve().parent / "file_manager.c"
PROGRAM = None
BUILD_DIR = None


def setUpModule():
    """Compile the program once, before any test runs."""
    global PROGRAM, BUILD_DIR
    compiler = os.environ.get("CC") or shutil.which("gcc") or shutil.which("cc")
    if not compiler:
        raise RuntimeError("No C compiler found. Install gcc first.")
    BUILD_DIR = tempfile.TemporaryDirectory()
    name = "file_manager.exe" if os.name == "nt" else "file_manager"
    PROGRAM = Path(BUILD_DIR.name) / name
    subprocess.run([compiler, "-Wall", "-Wextra", "-std=c99",
                    "-o", str(PROGRAM), str(SOURCE)], check=True)


def tearDownModule():
    if BUILD_DIR:
        BUILD_DIR.cleanup()


class FileManagerTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.folder = Path(self.temp.name)

    def tearDown(self):
        self.temp.cleanup()

    def run_program(self, *lines):
        """Type these lines into the program and return what it printed."""
        result = subprocess.run(
            [str(PROGRAM), "--no-color", "--no-clear", str(self.folder)],
            input="\n".join(lines) + "\n",
            capture_output=True, text=True, timeout=10)
        self.assertEqual(result.returncode, 0, result.stderr)
        return result.stdout

    def action(self, *answers):
        """One menu option and its answers, then Enter, then Exit."""
        return self.run_program(*answers, "", "0")

    def make(self, name, text="x"):
        path = self.folder / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)
        return path

    # ---- menu ------------------------------------------------------------

    def test_menu_and_exit(self):
        output = self.run_program("0")
        self.assertIn("FILE MANAGER SYSTEM USING C", output)
        self.assertIn("Goodbye", output)

    def test_invalid_choice(self):
        output = self.run_program("99", "", "0")
        self.assertIn("not a valid choice", output)

    def test_end_of_input(self):
        self.assertIn("Input closed", self.run_program())

    # ---- the eleven features ----------------------------------------------

    def test_list(self):
        self.make("notes.txt")
        (self.folder / "Maths").mkdir()
        output = self.action("1", "")
        self.assertIn("notes.txt", output)
        self.assertIn("1 folder(s), 1 file(s)", output)

    def test_change_directory(self):
        (self.folder / "sub").mkdir()
        self.run_program("2", "sub", "", "4", "inside", "", "0")
        self.assertTrue((self.folder / "sub" / "inside").is_dir())

    def test_create_file(self):
        self.action("3", "todo.txt", "first", "second", ":save")
        self.assertEqual((self.folder / "todo.txt").read_text(),
                         "first\nsecond\n")

    def test_append_to_file(self):
        path = self.make("log.txt", "old\n")
        self.action("3", "log.txt", "a", "new", ":save")
        self.assertEqual(path.read_text(), "old\nnew\n")

    def test_cancel_keeps_existing_file(self):
        path = self.make("log.txt", "old\n")
        self.action("3", "log.txt", "c")
        self.assertEqual(path.read_text(), "old\n")

    def test_create_folder(self):
        self.action("4", "Physics")
        self.assertTrue((self.folder / "Physics").is_dir())

    def test_view_file(self):
        self.make("a.txt", "hello from the test\n")
        output = self.action("5", "a.txt")
        self.assertIn("hello from the test", output)

    def test_view_missing_file(self):
        self.assertIn("[ERROR]", self.action("5", "nothing.txt"))

    def test_copy_binary_file(self):
        data = bytes(range(256)) * 400
        (self.folder / "a.bin").write_bytes(data)
        self.action("6", "a.bin", "b.bin")
        self.assertEqual((self.folder / "b.bin").read_bytes(), data)
        self.assertEqual((self.folder / "a.bin").read_bytes(), data)

    def test_copy_does_not_overwrite_by_default(self):
        self.make("a.txt", "new")
        target = self.make("b.txt", "keep me")
        self.action("6", "a.txt", "b.txt", "")
        self.assertEqual(target.read_text(), "keep me")

    def test_rename(self):
        old = self.make("draft.txt")
        self.action("7", "draft.txt", "final.txt")
        self.assertFalse(old.exists())
        self.assertTrue((self.folder / "final.txt").exists())

    def test_move_into_folder(self):
        self.make("notes.txt")
        (self.folder / "Maths").mkdir()
        self.action("7", "notes.txt", "Maths")
        self.assertTrue((self.folder / "Maths" / "notes.txt").exists())

    def test_delete_file_asks_first(self):
        path = self.make("old.txt")
        self.action("8", "old.txt", "")          # Enter means No
        self.assertTrue(path.exists())
        self.action("8", "old.txt", "y")
        self.assertFalse(path.exists())

    def test_delete_full_folder_needs_capital_yes(self):
        self.make("old/file.txt")
        self.action("8", "old", "yes")
        self.assertTrue((self.folder / "old").exists())
        self.action("8", "old", "YES")
        self.assertFalse((self.folder / "old").exists())

    def test_current_folder_cannot_be_deleted(self):
        output = self.action("8", ".")
        self.assertIn("cannot be deleted", output)
        self.assertTrue(self.folder.exists())

    def test_search_sub_folders(self):
        self.make("a/b/report.txt")
        output = self.action("9", "*.txt", "", "y")
        self.assertIn("1 match(es)", output)

    def test_file_information(self):
        self.make("a.txt", "one two\nthree\n")
        output = self.action("10", "a.txt")
        self.assertIn("2 line(s), 3 word(s)", output)

    def test_directory_tree(self):
        self.make("a/b/deep.txt")
        output = self.action("11", "", "")
        self.assertIn("deep.txt", output)
        self.assertIn("2 folder(s) and 1 file(s) shown", output)


if __name__ == "__main__":
    unittest.main(verbosity=2)
