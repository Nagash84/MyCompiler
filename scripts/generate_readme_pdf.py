#!/usr/bin/env python3
"""Convert a Markdown file into a styled A4 PDF using headless Chrome/Chromium."""

import html
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


def format_inline(text: str) -> str:
    """Convert inline backticks, bold, and italic Markdown spans to HTML."""
    code_spans = []

    def stash_code(m: re.Match) -> str:
        idx = len(code_spans)
        code_spans.append(f"<code>{html.escape(m.group(1))}</code>")
        return f"\x00CODE{idx}\x00"

    temp = re.sub(r"`([^`]+)`", stash_code, text)
    escaped = html.escape(temp)
    escaped = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", escaped)
    escaped = re.sub(r"\*(.+?)\*", r"<em>\1</em>", escaped)
    for idx, code_html in enumerate(code_spans):
        escaped = escaped.replace(f"\x00CODE{idx}\x00", code_html)
    return escaped


def split_table_row(line: str) -> list[str]:
    """Split a Markdown table row on unescaped pipe characters."""
    cells = []
    cur = []
    i = 0
    s = line.strip()
    if s.startswith("|"):
        s = s[1:]
    if s.endswith("|"):
        s = s[:-1]
    while i < len(s):
        if s[i] == "\\" and i + 1 < len(s) and s[i + 1] == "|":
            cur.append("|")
            i += 2
        elif s[i] == "|":
            cells.append("".join(cur).strip())
            cur = []
            i += 1
        else:
            cur.append(s[i])
            i += 1
    cells.append("".join(cur).strip())
    return cells


def extract_title(md: str, fallback: str) -> str:
    """Extract the first top-level Markdown heading for the PDF document title."""
    for line in md.splitlines():
        m = re.match(r"^#\s+(.+)$", line.strip())
        if m:
            return m.group(1).strip()
    return fallback


def md_to_html(md: str) -> str:
    """Convert Markdown text into HTML body markup."""
    lines = md.splitlines()
    out = []
    i = 0
    n = len(lines)

    while i < n:
        line = lines[i]
        stripped = line.strip()

        if not stripped:
            i += 1
            continue

        if stripped == "---":
            out.append("<hr/>")
            i += 1
            continue

        hm = re.match(r"^(#{1,4})\s+(.*)$", line)
        if hm:
            lvl = len(hm.group(1))
            out.append(f"<h{lvl}>{format_inline(hm.group(2))}</h{lvl}>")
            i += 1
            continue

        if stripped.startswith("```"):
            i += 1
            code_lines = []
            while i < n and not lines[i].strip().startswith("```"):
                code_lines.append(lines[i])
                i += 1
            i += 1
            code_text = html.escape("\n".join(code_lines))
            out.append(f"<pre><code>{code_text}</code></pre>")
            continue

        if (
            stripped.startswith("|")
            and i + 1 < n
            and re.match(r"^\|[\s:\-|]+\|$", lines[i + 1].strip())
        ):
            headers = split_table_row(line)
            i += 2
            out.append("<table><thead><tr>")
            for h in headers:
                out.append(f"<th>{format_inline(h)}</th>")
            out.append("</tr></thead><tbody>")
            while i < n and lines[i].strip().startswith("|"):
                row = split_table_row(lines[i])
                out.append("<tr>")
                for cell in row:
                    out.append(f"<td>{format_inline(cell)}</td>")
                out.append("</tr>")
                i += 1
            out.append("</tbody></table>")
            continue

        if re.match(r"^(\d+\.\s+|- )", line):
            is_ordered = bool(re.match(r"^\d+\.\s+", line))
            tag = "ol" if is_ordered else "ul"
            out.append(f"<{tag}>")
            while i < n:
                cur = lines[i]
                m = re.match(r"^\d+\.\s+(.*)$" if is_ordered else r"^- (.*)$", cur)
                if not m:
                    break
                out.append(f"<li>{format_inline(m.group(1))}")
                i += 1
                sub_items = []
                while i < n and re.match(r"^\s{2,}[-*]\s+(.*)$", lines[i]):
                    sm = re.match(r"^\s{2,}[-*]\s+(.*)$", lines[i])
                    sub_items.append(f"<li>{format_inline(sm.group(1))}</li>")
                    i += 1
                if sub_items:
                    out.append("<ul>" + "".join(sub_items) + "</ul>")
                out.append("</li>")
            out.append(f"</{tag}>")
            continue

        para = [stripped]
        i += 1
        while (
            i < n
            and lines[i].strip()
            and not re.match(r"^(#{1,4}\s|```|\||---|\d+\.\s|- )", lines[i].strip())
        ):
            para.append(lines[i].strip())
            i += 1
        out.append(f"<p>{format_inline(' '.join(para))}</p>")

    return "\n".join(out)


HTML_TEMPLATE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8"/>
<title>{title}</title>
<style>
  @page {{
    size: A4;
    margin: 16mm 15mm 16mm 15mm;
  }}
  body {{
    font-family: "DejaVu Sans", Arial, sans-serif;
    font-size: 10pt;
    line-height: 1.48;
    color: #1e293b;
    margin: 0;
  }}
  h1 {{
    font-size: 20pt;
    color: #0f172a;
    border-bottom: 2px solid #2563eb;
    padding-bottom: 6px;
    margin: 0 0 10px 0;
  }}
  h2 {{
    font-size: 13.5pt;
    color: #0f172a;
    border-bottom: 1px solid #cbd5e1;
    padding-bottom: 4px;
    margin: 18px 0 8px 0;
    page-break-after: avoid;
  }}
  h3 {{
    font-size: 11pt;
    color: #1e3a8a;
    margin: 12px 0 6px 0;
    page-break-after: avoid;
  }}
  h4 {{
    font-size: 10pt;
    color: #334155;
    margin: 10px 0 4px 0;
    page-break-after: avoid;
  }}
  p {{
    margin: 6px 0 8px 0;
  }}
  hr {{
    border: none;
    border-top: 1px solid #e2e8f0;
    margin: 14px 0;
  }}
  code {{
    font-family: "DejaVu Sans Mono", monospace;
    font-size: 8.8pt;
    background: #f1f5f9;
    padding: 1px 4px;
    border-radius: 3px;
    color: #0f172a;
  }}
  pre {{
    font-family: "DejaVu Sans Mono", monospace;
    font-size: 7.7pt;
    line-height: 1.38;
    background: #f8fafc;
    border: 1px solid #cbd5e1;
    border-left: 3px solid #2563eb;
    border-radius: 4px;
    padding: 8px 10px;
    margin: 8px 0 10px 0;
    white-space: pre-wrap;
    page-break-inside: avoid;
  }}
  pre code {{
    background: transparent;
    padding: 0;
    font-size: inherit;
  }}
  table {{
    width: 100%;
    border-collapse: collapse;
    margin: 8px 0 12px 0;
    font-size: 9pt;
    page-break-inside: avoid;
  }}
  th, td {{
    border: 1px solid #cbd5e1;
    padding: 6px 8px;
    text-align: left;
    vertical-align: top;
  }}
  th {{
    background: #eff6ff;
    color: #0f172a;
    font-weight: 700;
  }}
  tr:nth-child(even) td {{
    background: #f8fafc;
  }}
  ul, ol {{
    margin: 6px 0 8px 0;
    padding-left: 20px;
  }}
  li {{
    margin: 3px 0;
    break-inside: avoid;
  }}
</style>
</head>
<body>
{body}
</body>
</html>
"""


def find_browser() -> str | None:
    """Locate a Chromium/Chrome executable for headless PDF printing."""
    for candidate in ("google-chrome", "chromium", "chromium-browser"):
        found = shutil.which(candidate)
        if found:
            return found
    return None


def main() -> int:
    if len(sys.argv) > 3:
        print(f"Usage: {sys.argv[0]} [input.md [output.pdf]]", file=sys.stderr)
        return 2

    md_path = Path(sys.argv[1]) if len(sys.argv) >= 2 else Path("README.md")
    pdf_path = Path(sys.argv[2]) if len(sys.argv) == 3 else md_path.with_suffix(".pdf")

    if not md_path.is_file():
        print(f"Error: Markdown file not found: {md_path}", file=sys.stderr)
        return 1

    browser = find_browser()
    if browser is None:
        print("Error: google-chrome or chromium not found in PATH", file=sys.stderr)
        return 1

    markdown_text = md_path.read_text(encoding="utf-8")
    title = html.escape(extract_title(markdown_text, md_path.stem))
    body = md_to_html(markdown_text)
    html_doc = HTML_TEMPLATE.format(title=title, body=body)

    pdf_path = pdf_path.resolve()
    with tempfile.TemporaryDirectory() as tmpdir:
        html_path = Path(tmpdir) / "document.html"
        html_path.write_text(html_doc, encoding="utf-8")

        subprocess.run(
            [
                browser,
                "--headless",
                "--disable-gpu",
                "--no-pdf-header-footer",
                f"--print-to-pdf={pdf_path}",
                html_path.as_uri(),
            ],
            check=True,
        )

    print(f"Generated {pdf_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
