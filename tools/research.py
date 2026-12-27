"""Build the site's Research pages: research/*.md -> docs/research/*.html.

Run: python -I tools/research.py

Knows only what the pages use: # to ### headings, paragraphs of one line, "- " lists, tables, **bold**, `code`, [text](link).
A function, variable or file of the game in `code` becomes a link to it on GitHub, at the last commit that changed
the source, so its line stays right. An RR_ name or src/ path that doesn't exist stops the build.
"""
import html
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GITHUB = "https://github.com/MistakenMuffins/RR64_Decomp"

PAGE = """<!DOCTYPE html>
<!-- Made by tools/research.py from research/{source}: change that file, not this one. -->
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title} · Road Rash 64 decompilation</title>
<meta name="description" content="{description}">
<meta name="theme-color" content="#1b1014">
<link rel="stylesheet" href="style.css">
</head>
<body>
<nav><div class="wrap"><a href="../">Home</a><a href="./">Research</a><a href="../progress.html">Code map</a><a href="{github}">GitHub</a></div></nav>
<main class="wrap">
{body}
</main>
<footer><div class="wrap"><p>An unofficial fan project. It isn't affiliated with or endorsed by Electronic Arts, THQ, Nintendo or anyone else behind the original game.</p></div></footer>
</body>
</html>
"""


def git(*arguments):
    return subprocess.run(["git", *arguments], cwd=ROOT, check=True, capture_output=True, encoding="utf-8").stdout.strip()


def find_symbols():
    """Where each function and each s_ or g_ variable is defined: name -> (path, line)."""
    symbols = {}
    for path in sorted((ROOT / "src").rglob("*.c")):
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            found = re.match(r"[A-Za-z_][\w \*]*?\b(RR_\w+)\(.*[{,]$", line) or re.match(r"[A-Za-z_][\w \*]*?\b([sg]_\w+)[\[ ;]", line)
            if found and not line.startswith("extern"):
                symbols.setdefault(found[1], (path.relative_to(ROOT).as_posix(), number))
    return symbols


def code(text, symbols, commit):
    shown = f"<code>{html.escape(text)}</code>"
    if text in symbols:
        path, line = symbols[text]
        return f'<a href="{GITHUB}/blob/{commit}/{path}#L{line}">{shown}</a>'
    if text.startswith("src/") and (ROOT / text).is_file():
        return f'<a href="{GITHUB}/blob/{commit}/{text}">{shown}</a>'
    if text.startswith(("RR_", "s_", "g_", "src/")):
        sys.exit(f"not in the source: {text}")
    return shown


def inline(text, symbols, commit):
    parts = re.split(r"`([^`]+)`", text)
    for i, part in enumerate(parts):
        if i % 2:
            parts[i] = code(part, symbols, commit)
            continue
        part = html.escape(part, quote=False)
        part = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", part)
        parts[i] = re.sub(r"\[([^\]]+)\]\(([^)#]+?)(\.md)?(#[^)]*)?\)",
                          lambda m: f'<a href="{m[2]}{".html" if m[3] else ""}{m[4] or ""}">{m[1]}</a>', part)
    return "".join(parts)


def anchor(text):
    return re.sub(r"[^a-z0-9]+", "-", re.sub(r"\(likely\)", "", text.lower())).strip("-")


def table(lines, symbols, commit):
    """The first line has the headings, the second only dashes. A row's first cell is its heading."""
    rows = [[inline(cell.strip(), symbols, commit) for cell in line.strip().strip("|").split("|")] for line in lines]
    if len(rows) < 3 or any(len(row) != len(rows[0]) for row in rows):
        sys.exit(f"a table's rows differ in length: {lines[0]}")
    head = "".join(f'<th scope="col">{cell}</th>' if cell else "<td></td>" for cell in rows[0])
    body = "".join(f'<tr><th scope="row">{row[0]}</th>{"".join(f"<td>{cell}</td>" for cell in row[1:])}</tr>\n' for row in rows[2:])
    return f'<div class="table" tabindex="0"><table>\n<thead><tr>{head}</tr></thead>\n<tbody>\n{body}</tbody>\n</table></div>'


def build(source, symbols, commit):
    title, description, body, contents, in_list, rows = "", "", [], [], False, []
    for line in source.read_text(encoding="utf-8").splitlines() + [""]:
        if line.startswith("|"):
            rows.append(line)
            continue
        if rows:
            body.append(table(rows, symbols, commit))
            rows = []
        if in_list and not line.startswith("- "):
            body.append("</ul>")
            in_list = False
        if not line:
            continue
        heading = re.match(r"(#{1,3}) (.+)", line)
        if heading:
            level, text = len(heading[1]), heading[2]
            shown = inline(text, symbols, commit).replace(" (likely)", ' <span class="likely">likely</span>')
            if level == 1:
                title = text
                body.append(f"<h1>{shown}</h1>")
            else:
                body.append(f'<h{level} id="{anchor(text)}">{shown}</h{level}>')
                if level == 2:
                    contents.append(f'<a href="#{anchor(text)}">{shown}</a>')
                    if len(contents) == 1:
                        body.insert(-1, "CONTENTS")
        elif line.startswith("- "):
            if not in_list:
                body.append("<ul>")
                in_list = True
            body.append(f"<li>{inline(line[2:], symbols, commit)}</li>")
        else:
            description = description or line
            # The names at a paragraph's end get a line of their own.
            text, names = re.fullmatch(r"(.*?)((?:(?:^| )`(?:RR_|[sg]_|src/)[^`]+`,?)*)", line).groups()
            if text:
                body.append(f"<p>{inline(text, symbols, commit)}</p>")
            if names:
                body.append(f'<p class="names">{inline(names.strip().replace(",", ""), symbols, commit)}</p>')
    if in_list:
        body.append("</ul>")
    page = "\n".join(body).replace("CONTENTS", f'<div class="contents">{"".join(contents)}</div>')
    target = ROOT / "docs" / "research" / (source.stem + ".html")
    target.write_text(PAGE.format(source=source.name, title=html.escape(title), description=html.escape(description), github=GITHUB, body=page),
                      encoding="utf-8", newline="\n")
    print(target.relative_to(ROOT).as_posix())


def main():
    if git("status", "--porcelain", "--", "src"):
        sys.exit("src/ has changes that aren't committed, so the links' lines could be wrong")
    commit = git("log", "-1", "--format=%H", "--", "src")
    symbols = find_symbols()
    for source in sorted((ROOT / "research").glob("*.md")):
        build(source, symbols, commit)


main()
