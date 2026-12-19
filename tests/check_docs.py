#!/usr/bin/env python3
"""Checks that the manual page, the README and the -h help agree.

Usage: check_docs.py SOURCE_DIR MBPRINT EXAMPLE_CHECK

- every option of the program (getopt string in config.cpp) is documented in
  the man page, the README and the -h help, and nothing else is
- the defaults given by -h are the same in the man page and the README
- the EXAMPLES of the man page and the README are the same commands, in the
  same order, and each of them is a valid command line with a valid pattern
- the man page has no groff / mandoc warnings (when those tools are installed)
"""
import os
import re
import shlex
import shutil
import subprocess
import sys

src, mbprint, example_check = sys.argv[1:4]
failures = []


def fail(msg):
    failures.append(msg)
    print("[ FAIL ] " + msg)


def ok(msg):
    print("[  OK  ] " + msg)


def read(path):
    with open(os.path.join(src, path), encoding="utf-8") as f:
        return f.read()


def unroff(line):
    """Plain text of one roff line (enough for comparisons)."""
    line = line.replace("\\-", "-").replace("\\&", "").replace("\\e", "\\")
    line = re.sub(r"\\f[BIRP]", "", line)
    if line.startswith("."):
        parts = line.split(None, 1)
        line = parts[1] if len(parts) > 1 else ""
        line = line.replace('"', "")
        # .BR/.IR/.BI alternate fonts without spaces: join the words
        if parts[0] in (".BR", ".IR", ".RB", ".RI", ".BI", ".IB"):
            line = "".join(shlex.split(line, posix=True)) if line else ""
    return line


man_src = read("doc/mbprint.1.in")
readme = read("README.md")
config = read("config.cpp")
help_text = subprocess.run([mbprint, "-h"], capture_output=True, text=True).stdout

# ---------------------------------------------------------------- options
getopt = re.search(r'getopt\(argc, argv, "([^"]+)"\)', config).group(1)
options = [c for c in getopt if c != ":"]


def man_option_paragraphs():
    """option letter -> plain text of its .TP paragraph in OPTIONS"""
    section = man_src.split(".SH OPTIONS", 1)[1].split("\n.SH ", 1)[0]
    result = {}
    for block in section.split("\n.TP\n")[1:]:
        lines = block.split("\n")
        m = re.match(r"\.BI? \\-(\w)", lines[0])
        if m:
            text = " ".join(unroff(l) for l in lines[1:] if not l.startswith(".SS"))
            result[m.group(1)] = re.sub(r"\s+", " ", text)
    return result


def readme_option_rows():
    result = {}
    for m in re.finditer(r"^\| `-(\w)[^`]*` \| (.*) \|$", readme, re.M):
        result[m.group(1)] = m.group(2)
    return result


def help_option_lines():
    result = {}
    lines = help_text.split("\n")
    for i, line in enumerate(lines):
        m = re.match(r"^ -(\w) ", line)
        if m:
            text = line
            # continuation lines are indented further
            j = i + 1
            while j < len(lines) and re.match(r"^ {10,}\S", lines[j]):
                text += " " + lines[j].strip()
                j += 1
            result[m.group(1)] = text
    return result


man_opts, readme_opts, help_opts = man_option_paragraphs(), readme_option_rows(), help_option_lines()
for name, documented in (("man page", man_opts), ("README", readme_opts), ("-h help", help_opts)):
    missing = [o for o in options if o not in documented]
    extra = [o for o in documented if o not in options]
    if missing or extra:
        fail("%s options: missing %s, unknown %s" % (name, missing, extra))
    else:
        ok("%s documents all %d options" % (name, len(options)))

for o, line in sorted(help_opts.items()):
    for default in re.findall(r"default ([^,);]+)", line):
        default = default.strip()
        for name, documented in (("man page", man_opts), ("README", readme_opts)):
            if default not in documented.get(o, ""):
                fail("-%s: default '%s' from -h is not in the %s" % (o, default, name))
ok("defaults compared") if not any("default" in f for f in failures) else None

# ---------------------------------------------------------------- examples
def man_examples():
    section = man_src.split(".SH EXAMPLES", 1)[1].split("\n.SH ", 1)[0]
    blocks = re.findall(r"^\.EX\n(.*?)\n\.EE$", section, re.M | re.S)
    return [unroff(l) for b in blocks for l in b.split("\n")]


def readme_examples():
    section = readme.split("\n## Examples", 1)[1].split("\n## ", 1)[0]
    blocks = re.findall(r"^```sh\n(.*?)\n```$", section, re.M | re.S)
    return [l for b in blocks for l in b.split("\n")]


man_ex, readme_ex = man_examples(), readme_examples()
if man_ex == readme_ex:
    ok("man page and README have the same %d examples" % len(man_ex))
else:
    fail("examples differ between the man page and the README")
    for a, b in zip(man_ex + [""] * len(readme_ex), readme_ex + [""] * len(man_ex)):
        if a != b:
            print("    man:    " + a + "\n    README: " + b)
            break


def mbprint_args(command):
    """Arguments of mbprint in a documented shell command."""
    m = re.search(r"\$\((mbprint [^)]*)\)", command)   # T=$(mbprint ...)
    if m:
        command = m.group(1)
    tokens = shlex.split(command[command.index("mbprint"):])
    args = []
    for t in tokens[1:]:
        if t in ("|", ">", ">>", "||", "&&"):
            break
        args.append(t)
    return args


# Every mbprint command shown anywhere in the documentation must be valid.
all_commands = set(man_ex) | set(readme_ex)
for block in re.findall(r"^\.EX\n(.*?)\n\.EE$", man_src, re.M | re.S):
    all_commands |= {unroff(l) for l in block.split("\n")}
for lang, block in re.findall(r"^```(sh)?\n(.*?)\n```$", readme, re.M | re.S):
    for l in block.split("\n"):
        if l.startswith("$ mbprint -"):              # console transcript
            all_commands.add(l[2:])
        elif lang and (l.startswith("mbprint -") or "$(mbprint" in l):
            all_commands.add(l)
all_commands |= {l.strip() for l in help_text.split("\n") if l.strip().startswith("mbprint -")}
bad = 0
for command in sorted(all_commands):
    if "mbprint" not in command:
        continue
    r = subprocess.run([example_check] + mbprint_args(command), capture_output=True, text=True)
    if r.returncode != 0:
        bad += 1
        fail("invalid example: %s\n    %s" % (command, (r.stderr or r.stdout).strip()))
if not bad:
    ok("all %d documented commands are valid" % len(all_commands))

# ---------------------------------------------------------------- man lint
page = os.path.join(os.path.dirname(os.path.abspath(mbprint)), "mbprint.1")
linted = False
if shutil.which("mandoc"):
    linted = True
    r = subprocess.run(["mandoc", "-T", "lint", "-W", "warning", page], capture_output=True, text=True)
    fail("mandoc: " + (r.stdout + r.stderr).strip()) if r.returncode else ok("mandoc lint")
if shutil.which("groff"):
    linted = True
    r = subprocess.run(["groff", "-man", "-ww", "-z", page], capture_output=True, text=True)
    fail("groff: " + r.stderr.strip()) if (r.returncode or r.stderr.strip()) else ok("groff lint")
if not linted:
    print("[ SKIP ] man page lint (install mandoc or groff)")

sys.exit(1 if failures else 0)
