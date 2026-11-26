#!/usr/bin/env python3
"""Writes docs/help/, the offline copy of the GUI help pages for the release packages, from the
help pages of the web site (https://datareel.com/encrypted_password_database/help/), so the
installed help is the help of the installed release and works with no network (air-gapped,
classified and CAC networks, hosts behind a proxy). Help > Help Contents in the GUI opens it;
Help > Online Help still opens the web site.

The web site's new-layout pages (help/<name>.php, made by the site's
tools/dr2_site/convert_pages.py from help/<name>1.php) are the source: only their
<article class="dr2-doc"> is used. Links between help pages become .html links, site links
become https://datareel.com/ links, and the images and text files the pages use are copied.

Run from the repository root at release time, after the web site help pages are updated:
  python3 docs/make_help_html.py [websites repository] [--ref=git ref]
The websites repository defaults to ../websites. With --ref the pages are read from that
commit or branch (for example --ref=aws/epdb-2026-108-docs) instead of the working tree.
"""
import html
import os
import re
import shutil
import subprocess
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
OUT = os.path.join(REPO, 'docs', 'help')
HELP = 'datareel/encrypted_password_database/help'
CSS_DOCS = 'datareel/css/dr2_docs.css'
CSS_ALL = 'datareel/css/dr2_all_pages.css'
SITE_URL = 'https://datareel.com'

args = [a for a in sys.argv[1:] if not a.startswith('--ref=')]
ref = next((a[6:] for a in sys.argv[1:] if a.startswith('--ref=')), None)
site = os.path.abspath(args[0] if args else os.path.join(REPO, '..', 'websites'))
if not os.path.isdir(os.path.join(site, 'datareel')) and ref is None:
    sys.exit(f'{site} is not a websites repository checkout')


def read(path, binary=False):
    """A file of the websites repository, from the working tree or from --ref."""
    if ref is None:
        with open(os.path.join(site, path), 'rb') as f:
            data = f.read()
    else:
        data = subprocess.run(['git', '-C', site, 'show', f'{ref}:{path}'], check=True,
                              capture_output=True).stdout
    return data if binary else data.decode('utf-8')


def listdir(path):
    if ref is None:
        return sorted(os.listdir(os.path.join(site, path)))
    out = subprocess.run(['git', '-C', site, 'ls-tree', '--name-only', f'{ref}:{path}'], check=True,
                         capture_output=True, text=True).stdout
    return sorted(out.split())


version = open(os.path.join(REPO, 'version.txt')).read().strip()

# The help pages: help/<name>.php, not the classic copies help/<name>1.php
pages = [n for n in listdir(HELP) if n.endswith('.php') and not re.search(r'1\.php$', n)]
if 'index.php' not in pages:
    sys.exit('no help/index.php in the web site')

# Colors: the light and dark variables of the site, then the documentation styles
all_css = read(CSS_ALL)
light = re.search(r':root,\s*\[data-bs-theme="light"\]\s*\{(.*?)\}', all_css, re.S).group(1)
dark = re.search(r'\[data-bs-theme="dark"\]\s*\{(.*?)\}', all_css, re.S).group(1)
css = (f'/* Offline help styles, made by docs/make_help_html.py from {CSS_ALL} and {CSS_DOCS} */\n'
       f':root {{{light}}}\n[data-bs-theme="dark"] {{{dark}}}\n'
       'body { margin: 0; background: var(--dr2-bg); color: var(--dr2-text); font: 16px/1.55 var(--dr2-font); }\n'
       'a { color: var(--dr2-link); } a:hover { color: var(--dr2-link-hover); }\n'
       '.help-wrap { max-width: 980px; margin: 0 auto; padding: 20px 16px 40px; }\n'
       '.help-top { color: var(--dr2-muted); font-size: 14px; margin: 0 0 6px; }\n'
       '.help-wrap h1.help-title { font-size: 26px; margin: 0 0 16px; }\n'
       '.help-nav { display: flex; flex-wrap: wrap; gap: 8px 20px; margin: 18px 0 0; font-size: 14px; }\n'
       '.help-nav .help-online { color: var(--dr2-muted); }\n'
       + read(CSS_DOCS).replace('@charset "UTF-8";', ''))

if os.path.isdir(OUT):
    shutil.rmtree(OUT)
os.makedirs(os.path.join(OUT, 'images'))
with open(os.path.join(OUT, 'help.css'), 'w', encoding='utf-8') as f:
    f.write(css)

INCLUDE = re.compile(r"<\?php\s*echo htmlspecialchars\(\(string\)@file_get_contents\(__DIR__ \. '/([^']+)'\), ENT_QUOTES, 'UTF-8'\);\s*\?>")
files = set()


def link(m):
    attr, url = m.group(1), m.group(2).strip()
    if re.match(r'(https?:|mailto:|#)', url):
        return f'{attr}="{url}"'
    if url.startswith('/'):
        return f'{attr}="{SITE_URL}{url}"'
    name, frag = (url.split('#', 1) + [''])[:2]
    frag = '#' + frag if frag else ''
    if name.endswith('.php'):
        base = name[:-4]
        if base + '.php' in pages:
            return f'{attr}="{base}.html{frag}"'
        return f'{attr}="{SITE_URL}/encrypted_password_database/help/{url}"'
    files.add(name)  # an image or text file next to the pages
    return f'{attr}="{name}{frag}"'


for page in pages:
    src = read(f'{HELP}/{page}')
    m = re.search(r'(<article class="dr2-doc">.*?</article>)', src, re.S)
    if not m:
        print(f'skipped {page}: no article')
        continue
    body = INCLUDE.sub(lambda i: html.escape(read(f'{HELP}/{i.group(1)}'), quote=True), m.group(1))
    if '<?' in body:
        sys.exit(f'{page}: the article holds PHP code the script does not know')
    body = re.sub(r'\b(href|src)="([^"]*)"', link, body)
    t = re.search(r"\$PageDescription = '([^']*)'", src)
    h = re.search(r"dr2_page_head\(array\(.*?\), '[^']*', '((?:[^'\\]|\\.)*)'", src, re.S)
    title = (h.group(1) if h else (t.group(1) if t else page[:-4])).replace("\\'", "'")
    name = page[:-4]
    online = f'{SITE_URL}/encrypted_password_database/help/{page}'
    nav = '' if name == 'index' else '<a href="index.html">Help contents</a>'
    out = f'''<!doctype html>
<html lang="en" data-bs-theme="light"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title} - Encrypted Password Database {version} Help</title>
<link rel="stylesheet" href="help.css">
<script>if (window.matchMedia && matchMedia('(prefers-color-scheme: dark)').matches) document.documentElement.setAttribute('data-bs-theme', 'dark');</script>
</head><body><div class="help-wrap">
<p class="help-top">Encrypted Password Database {version} help, installed with the program</p>
<h1 class="help-title">{title}</h1>
{body}
<p class="help-nav">{nav}<span class="help-online">Latest version of this page: <a href="{online}">{online}</a></span></p>
</div></body></html>
'''
    with open(os.path.join(OUT, name + '.html'), 'w', encoding='utf-8') as f:
        f.write(out)

for name in sorted(files):
    data = read(f'{HELP}/{name}', binary=True)
    with open(os.path.join(OUT, name), 'wb') as f:
        f.write(data)

size = sum(os.path.getsize(os.path.join(d, n)) for d, _, ns in os.walk(OUT) for n in ns)
print(f'wrote docs/help: {len(pages)} pages, {len(files)} images and text files, {size // 1024} KB'
      f' (from {ref or site})')
