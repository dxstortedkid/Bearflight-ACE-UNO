# SPDX-License-Identifier: GPL-3.0-only
"""Check inline Markdown links, ATX headings and fenced Mermaid diagrams."""

import json
import os
from pathlib import Path
import re
import subprocess
from urllib.parse import unquote, urlsplit


def scan(path):
    anchors, links, diagrams = set(), [], []
    fence = None
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if fence:
            if re.fullmatch(rf" {{0,3}}{fence[0]}{{{len(fence)},}}\s*", line):
                if diagram is not None:
                    diagrams.append((str(path), start, "\n".join(diagram)))
                fence = None
            elif diagram is not None:
                diagram.append(line)
            continue
        match = re.match(r"^ {0,3}(`{3,}|~{3,})(.*)", line)
        if match:
            fence, info = match.groups()
            start = number
            diagram = [] if info.strip() == "mermaid" else None
            continue
        heading = re.match(r"^ {0,3}#{1,6}\s+(.+)", line)
        if heading:
            text = re.sub(r"\[([^]]+)\]\([^)]+\)", r"\1", heading[1]).strip()
            base = re.sub(r"[^\w -]", "", text.lower()).replace(" ", "-")
            anchor = base
            i = 0
            while anchor in anchors:
                i += 1
                anchor = f"{base}-{i}"
            anchors.add(anchor)
        for target in re.findall(r"\]\((<[^>]+>|[^\s)]+)(?:\s+\"[^\"]*\")?\)", line):
            links.append((number, target.strip("<>")))
    if fence and diagram is not None:
        raise ValueError(f"{path}:{start}: unclosed Mermaid block")
    return anchors, links, diagrams


def check_links(root):
    paths = subprocess.check_output(["git", "ls-files", "-z", "--cached", "--others",
                                     "--exclude-standard", "*.md"], cwd=root)
    files = [root / os.fsdecode(p) for p in paths.split(b"\0") if p]
    pages = {file: scan(file) for file in files if file.is_file()}
    errors, diagrams = [], []
    count = 0
    for source, (_, links, blocks) in pages.items():
        diagrams.extend(blocks)
        for number, target in links:
            url = urlsplit(target)
            if url.scheme or url.netloc:
                continue
            count += 1
            dest = (source.parent / unquote(url.path)).resolve() if url.path else source
            if not dest.is_relative_to(root) or not dest.exists():
                reason = "missing or outside repository"
            elif url.fragment and dest.suffix.lower() == ".md" and (
                    dest not in pages or unquote(url.fragment) not in pages[dest][0]):
                reason = "missing heading"
            else:
                continue
            errors.append(f"{source.relative_to(root)}:{number}: {reason}: {target}")
    if errors:
        raise ValueError("\n".join(errors))
    print(f"PASS: {len(pages)} Markdown files, {count} local links", flush=True)
    return diagrams


def check_mermaid(diagrams):
    if not diagrams:
        raise ValueError("No Mermaid diagrams found")
    directory = Path(os.environ["MERMAID_DIR"]) if os.getenv("MERMAID_DIR") else Path.cwd()
    script = """
        import { JSDOM } from 'jsdom';
        import { readFileSync } from 'node:fs';
        globalThis.window = new JSDOM('').window;
        globalThis.document = window.document;
        const { default: mermaid } = await import('mermaid');
        for (const [file, line, source] of JSON.parse(readFileSync(0, 'utf8'))) {
            try { await mermaid.parse(source); }
            catch (e) { console.error(`${file}:${line}: ${e.message}`); process.exit(1); }
        }
    """
    subprocess.run(["node", "--input-type=module", "-e", script], cwd=directory,
                   input=json.dumps(diagrams), text=True, check=True)
    print(f"PASS: {len(diagrams)} Mermaid diagrams")
