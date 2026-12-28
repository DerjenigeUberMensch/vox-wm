import argparse
import json
import sys
from pathlib import Path
from model import Function, Parameter, DocError
from scanner import ScanFunctions
from parser import ParseDocs
from registry import Registry
from validator import ValidateDoc
from renderer import WriteDocs

HERE = Path(__file__).resolve().parent


# A saved scan can be used for tests and offline generation when source is absent.
def LoadSymbols(path: Path):
    data = json.loads(path.read_text(encoding='utf-8'))
    funcs = []
    for item in data:
        item = dict(item)
        item['params'] = [Parameter(**arg) for arg in item['params']]
        funcs.append(Function(**item))
    return funcs


def SaveSymbols(funcs, path: Path):
    data = []
    for func in funcs:
        item = dict(vars(func))
        item['params'] = [dict(type_name=p.type, name=p.name) for p in func.params]
        data.append(item)
    path.write_text(json.dumps(data, indent=2) + '\n', encoding='utf-8')


def BuildDocs(args):
    if(args.symbols):
        functions = LoadSymbols(args.symbols)
    else:
        functions = ScanFunctions(args.compile_db, args.root, args.source)
    registry = Registry(functions)
    docs = ParseDocs(args.content)
    warnings = []
    for doc in docs:
        registry.AddDoc(doc)
        warnings.extend(ValidateDoc(doc))
    for warning in warnings:
        print('Warning: ' + warning, file=sys.stderr)
    if(warnings and args.strict):
        raise DocError('Documentation warnings are errors in strict mode')
    count = WriteDocs(registry, args.output)
    if(args.save_symbols):
        SaveSymbols(functions, args.save_symbols)
    print(f'Scanned {len(registry.functions)} unique functions; generated {count} documented pages.')


def main():
    parser = argparse.ArgumentParser(description='Handwritten Markdown C reference generator')
    parser.add_argument('--compile-db', type=Path, default=HERE / 'example/compile_commands.json')
    parser.add_argument('--root', type=Path, default=HERE / 'example')
    parser.add_argument('--source', type=Path, action='append', help='Restrict declarations to these paths; repeatable.')
    parser.add_argument('--content', type=Path, default=HERE / 'content')
    parser.add_argument('--output', type=Path, default=HERE / 'docs')
    parser.add_argument('--symbols', type=Path, help='Use a saved symbol index instead of running Clang.')
    parser.add_argument('--save-symbols', type=Path, help='Save the extracted symbol index as JSON.')
    parser.add_argument('--strict', action='store_true', help='Fail on undocumented parameters or return values.')
    args = parser.parse_args()
    try:
        BuildDocs(args)
    except (DocError, OSError, ValueError, KeyError) as err:
        print('Error: ' + str(err), file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
