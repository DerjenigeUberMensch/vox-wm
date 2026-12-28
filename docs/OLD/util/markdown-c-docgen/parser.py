import re
from pathlib import Path
from model import Doc, DocError

# Level-one headings start a symbol. Level-two and deeper headings remain prose.
HEADING_RE = re.compile(r'^#\s+([A-Za-z_][A-Za-z0-9_]*|[^\s:]+::[A-Za-z_][A-Za-z0-9_]*)\s*$')
DIRECTIVE_RE = re.compile(r'^--\s+([A-Za-z_][\w-]*)([?!]?)(?:\s*:\s*(.*))?\s*$')
FENCE_RE = re.compile(r'^ {0,3}(`{3,}|~{3,})(.*)$')


def GetFence(line: str, fence: str | None):
    match = FENCE_RE.match(line)
    if(not match):
        return fence, False
    mark, rest = match.groups()
    if(fence is None):
        return mark, True
    if(mark[0] == fence[0] and len(mark) >= len(fence) and not rest.strip()):
        return None, True
    return fence, True


def ParseDocFile(file: Path, content: Path):
    docs = []
    current = None
    lines = []
    fence = None
    rel = file.relative_to(content)
    section = rel.parent.as_posix() if(rel.parent != Path('.')) else file.stem
    for i, line in enumerate(file.read_text(encoding='utf-8').splitlines(), 1):
        fence, is_fence = GetFence(line, fence)
        if(fence is not None or is_fence):
            if(current is None):
                raise DocError(f'{file}:{i}: Code block before symbol heading')
            lines.append(line)
            continue
        match = HEADING_RE.fullmatch(line)
        if(match):
            if(current is not None):
                current.description = '\n'.join(lines).strip()
                docs.append(current)
            current = Doc(match.group(1), section, rel.as_posix(), i)
            lines = []
            continue
        if(current is None):
            if(line.strip()):
                raise DocError(f'{file}:{i}: Expected # symbol heading')
            continue
        if(line.startswith('-- ')):
            match = DIRECTIVE_RE.fullmatch(line)
            if(not match):
                raise DocError(f'{file}:{i}: Invalid directive: {line}')
            current.directives.append((*match.groups(), i))
            continue
        lines.append(line)
    if(fence is not None):
        raise DocError(f'{file}: Unclosed code fence')
    if(current is not None):
        current.description = '\n'.join(lines).strip()
        docs.append(current)
    return docs


def ParseDocs(content: Path):
    if(not content.is_dir()):
        raise DocError(f'Documentation source directory not found: {content}')
    docs = []
    for file in sorted(content.rglob('*.md')):
        if(file.is_file() and not file.is_symlink()):
            docs.extend(ParseDocFile(file, content))
    if(not docs):
        raise DocError(f'No symbol definitions in {content}')
    return docs
