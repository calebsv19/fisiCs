import subprocess
import unittest
from unittest.mock import patch

from run_binary_support import run_compile, run_program


class TimeoutOutputTests(unittest.TestCase):
    def test_compile_keeps_redirected_diagnostic(self):
        error = subprocess.TimeoutExpired(["cc"], 10, output=b"partial\xff")
        with patch("subprocess.run", side_effect=error):
            result = run_compile(["cc"], ".", {}, 10, "default")
        self.assertEqual(result, dict(timed_out=True, exit_code=None, output="partial\ufffd"))

    def test_program_keeps_streams_separate(self):
        for stdout, stderr in [(None, None), (b"out", None), (None, b"err"), (b"out", b"err\xff")]:
            with self.subTest(stdout=stdout, stderr=stderr):
                error = subprocess.TimeoutExpired(["app"], 3, output=stdout, stderr=stderr)
                with patch("subprocess.run", side_effect=error):
                    result = run_program(["app"], ".", {}, "", 3, "default")
                self.assertEqual(result, dict(
                    timed_out=True,
                    exit_code=None,
                    stdout=(stdout or b"").decode("utf-8", errors="replace"),
                    stderr=(stderr or b"").decode("utf-8", errors="replace"),
                ))


if __name__ == "__main__":
    unittest.main()
