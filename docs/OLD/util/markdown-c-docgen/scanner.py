import json
import os
import shlex
from pathlib import Path
from model import Function, Parameter, DocError

# Bear provides the same include paths and defines used by the compiler.
def GetCompileCommands(compile_db: Path):
    with compile_db.open('r', encoding='utf-8') as file:
        commands = json.load(file)
    if(not isinstance(commands, list) or not commands):
        raise DocError(f'Empty or invalid compilation database: {compile_db}')
    return commands


def GetCompilerArgs(command: dict, source: Path, directory: Path):
    argv = command.get('arguments') or shlex.split(command['command'])
    if(not argv):
        raise DocError('Empty compilation command')
    # Skip the compiler executable and common compiler-cache wrappers.
    i = 0
    while(i < len(argv) and Path(argv[i]).name in ('ccache', 'sccache', 'distcc')):
        i += 1
    if(i >= len(argv)):
        raise DocError('Missing compiler in compilation command')
    i += 1
    args = []
    while(i < len(argv)):
        arg = argv[i]
        i += 1
        # These options control output/dependency generation, not parsing.
        if(arg in ('-c', '-S', '-E', '-M', '-MM', '-MD', '-MMD', '-MP', '-MG')):
            continue
        if(arg in ('-o', '-MF', '-MT', '-MQ', '-MJ', '--output')):
            if(i >= len(argv)):
                raise DocError(f'Missing value for {arg}')
            i += 1
            continue
        if(arg.startswith(('-MF', '-MT', '-MQ', '-MJ', '--output=')) or
           (arg.startswith('-o') and len(arg) > 2)):
            continue
        if(not arg.startswith('-') and (directory / arg).resolve() == source):
            continue
        args.append(arg)
    return args


def GetSourceSignature(cursor, cindex):
    # Read exact source spelling instead of guessing how C declarators work.
    start = cursor.extent.start
    end = cursor.extent.end
    for child in cursor.get_children():
        if(child.kind == cindex.CursorKind.COMPOUND_STMT):
            end = child.extent.start
            break
    if(not start.file or not end.file or start.file.name != end.file.name):
        raise DocError(f'Cannot extract source range for {cursor.spelling}')
    signature = Path(start.file.name).read_bytes()[start.offset:end.offset]
    signature = signature.decode('utf-8').strip().rstrip(';').rstrip()
    if(not signature):
        raise DocError(f'Empty declaration for {cursor.spelling}')
    return signature + ';'


def ScanFunctions(compile_db: Path, root: Path, sources: list[Path] | None = None):
    try:
        from clang import cindex
    except ImportError as err:
        raise DocError('Install the Clang Python bindings: pip install libclang') from err

    compile_db = compile_db.resolve()
    root = root.resolve()
    sources = [p.resolve() for p in sources or [root]]
    commands = GetCompileCommands(compile_db)
    index = cindex.Index.create()
    functions = []
    old_dir = Path.cwd()
    try:
        for command in commands:
            directory = (compile_db.parent / command['directory']).resolve()
            source = (directory / command['file']).resolve()
            # Parsing runs in the recorded working directory (sequentially).
            os.chdir(directory)
            args = GetCompilerArgs(command, source, directory)
            unit = index.parse(str(source), args=args)
            errors = [str(d) for d in unit.diagnostics if(d.severity >= cindex.Diagnostic.Error)]
            if(errors):
                raise DocError(f'Clang could not parse {source}:\n' + '\n'.join(errors))
            # C function declarations at translation-unit scope, including headers.
            for cursor in unit.cursor.get_children():
                if(cursor.kind != cindex.CursorKind.FUNCTION_DECL or not cursor.location.file):
                    continue
                file = Path(cursor.location.file.name).resolve()
                if(not file.is_relative_to(root) or not any(file == p or file.is_relative_to(p) for p in sources)):
                    continue
                params = [Parameter(arg.type.spelling, arg.spelling) for arg in cursor.get_arguments()]
                func = Function(cursor.spelling, cursor.result_type.spelling, params,
                                GetSourceSignature(cursor, cindex), file.relative_to(root).as_posix(),
                                cursor.location.line, cursor.linkage == cindex.LinkageKind.INTERNAL,
                                cursor.is_definition(), cursor.type.is_function_variadic(),
                                cursor.type.get_canonical().spelling)
                functions.append(func)
    finally:
        os.chdir(old_dir)
    return functions
