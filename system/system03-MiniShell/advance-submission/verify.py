#!/usr/bin/env python3
from hashlib import sha256
from pathlib import Path
import difflib
import platform
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
SOURCE = HERE / "shell.cpp"

# Carry out each case in a fresh process.
EXTRA = [
    ("cd-redirection-cwd",
     "mkdir docs\necho data > in\ncd docs < in > log\npwd\nls\ncd /\nls\ncat log\nexit\n",
     "/docs\ndocs\nin\nlog\n"),
    ("cd-redirection-fails",
     "mkdir docs\ncd docs < missing\npwd\nexit\n", "ERROR\n/\n"),
    ("cd-needs-argument",
     "echo docs > in\ncd < in\npwd\nexit\n", "ERROR\n/\n"),
    ("ls-argument-and-stdin",
     "mkdir docs\ntouch docs/a\necho words > in\nls docs < in\nls < in\nexit\n",
     "a\ndocs\nin\n"),
    ("pipeline-final-result",
     "echo first | echo second | cat\nexit\n", "second\n"),
    ("pipeline-runtime-error",
     "echo data | tee first | cat missing | tee later\nls\ncat first\nexit\n",
     "ERROR\nfirst\ndata\n"),
    ("pipeline-syntax-error",
     "echo data | tee first | cat >\nls\nexit\n", "ERROR\n"),
    ("exit-standalone",
     "echo data > in\nexit < in\nexit > out\npwd\nls\nexit\nunknown\n",
     "ERROR\nERROR\n/\nin\n"),
    ("blank-crlf-eof",
     "\r\n  \t\r\necho hello  world\r\npwd\r\n", "hello world\n/\n"),
    ("pipeline-command-arguments",
     "echo ignored | mkdir docs\necho ignored | touch docs/a\nls docs\nexit\n", "a\n"),
]


def normalized(data):
    return data.replace(b"\r\n", b"\n")


def check(executable, case_name, input_data, expected):
    try:
        result = subprocess.run([str(executable)], input=input_data, capture_output=True,
                                timeout=5, cwd=executable.parent)
    except subprocess.TimeoutExpired:
        print(f"FAIL {case_name}: timed out")
        return False

    actual = normalized(result.stdout)
    expected = normalized(expected)
    ok = result.returncode == 0 and not result.stderr and actual == expected
    print(f"{'PASS' if ok else 'FAIL'} {case_name}")
    if not ok:
        print(f"  returncode={result.returncode} stderr={result.stderr!r}")
        diff = difflib.unified_diff(expected.decode(errors="replace").splitlines(),
                                   actual.decode(errors="replace").splitlines(),
                                   fromfile="expected", tofile="actual", lineterm="")
        print("\n".join(diff))
        print(f"  expected={expected!r}\n  actual={actual!r}")
    return ok


def main():
    compiler = subprocess.check_output(["g++", "--version"], text=True).splitlines()[0]
    os_description = platform.freedesktop_os_release().get("PRETTY_NAME", "Linux")
    print(os_description)
    print(f"{platform.system()} {platform.release()}")
    print(compiler)
    print(f"shell.cpp SHA-256: {sha256(SOURCE.read_bytes()).hexdigest()}")
    print("Build: g++ -std=c++17 shell.cpp -o minishell")
    print("Compare: exact stdout after CRLF normalization, empty stderr, exit status 0")
    with tempfile.TemporaryDirectory(prefix="minishell-advance-") as tmp:
        executable = Path(tmp) / "minishell"
        subprocess.run(["g++", "-std=c++17", str(SOURCE), "-o", str(executable)], check=True)
        samples = [HERE / "tests" / f"example{number}.in" for number in range(1, 9)]
        course_pass = sum(check(executable, case.stem, case.read_bytes(),
                                case.with_suffix(".out").read_bytes()) for case in samples)
        extra_pass = sum(check(executable, name, data.encode(), expected.encode())
                         for name, data, expected in EXTRA)
    print(f"Course examples: {course_pass}/{len(samples)}")
    print(f"Additional cases: {extra_pass}/{len(EXTRA)}")
    return int((course_pass, extra_pass) != (len(samples), len(EXTRA)))


if __name__ == "__main__":
    raise SystemExit(main())
