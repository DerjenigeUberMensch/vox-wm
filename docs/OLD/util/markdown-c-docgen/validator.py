from model import DocError

# Add semantic directives here instead of changing the line parser.
FIELDS = {
    'returns', 'requires', 'ensures', 'modifies', 'frees', 'ownership',
    'complexity', 'warning', 'note', 'see', 'since', 'section'
}
FLAGS = {'internal', 'deprecated', 'experimental', 'thread-safe'}


def ValidateDoc(doc):
    params = {param.name: param for param in doc.function.params if param.name}
    warnings = []
    for name, modifier, value, line in doc.directives:
        location = f'{doc.file}:{line}'
        # Escape for parameters whose names collide with built-in directives:
        # -- param: requires: description
        if(name == 'param' and not modifier):
            name, sep, value = (value or '').partition(':')
            name = name.strip()
            value = value.strip()
            if(not sep or name not in params):
                raise DocError(f'{location}: Invalid parameter override')
        elif(name in FLAGS and not modifier):
            if(value is not None):
                raise DocError(f'{location}: {name} does not accept a value')
            doc.flags.add(name)
            continue
        elif(name in FIELDS and not modifier):
            if(not value):
                raise DocError(f'{location}: {name} requires a value')
            if(name == 'section'):
                doc.section = value
            else:
                doc.fields.setdefault(name, []).append(value)
            continue
        if(name not in params):
            raise DocError(f'{location}: Unknown parameter or directive: {name}')
        if(name in doc.params):
            raise DocError(f'{location}: Duplicate parameter: {name}')
        if(value is None):
            raise DocError(f'{location}: Missing parameter description: {name}')
        doc.params[name] = (value, {'?': True, '!': False, '': None}[modifier])
    for name in params:
        if(name not in doc.params):
            warnings.append(f'{doc.file}:{doc.line}: {doc.name}: undocumented parameter {name}')
    if(doc.function.return_type != 'void' and not doc.fields.get('returns')):
        warnings.append(f'{doc.file}:{doc.line}: {doc.name}: undocumented return value')
    return warnings
