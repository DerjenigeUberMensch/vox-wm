from collections import defaultdict
from model import DocError


def GetFunctionKey(func):
    # Static functions can have the same name in separate translation units.
    if(func.internal):
        return f'{func.file}::{func.name}'
    return func.name


def GetTypeSignature(func):
    return (func.return_type, tuple(p.type for p in func.params), func.variadic)


def CompatibleTypes(a, b):
    if(a.canonical and b.canonical):
        return a.canonical == b.canonical
    return GetTypeSignature(a) == GetTypeSignature(b)


class Registry:
    def __init__(self, function_list):
        self.functions = {}
        self.names = defaultdict(list)
        self.files = defaultdict(list)
        self.docs = {}
        for func in function_list:
            key = GetFunctionKey(func)
            old = self.functions.get(key)
            if(old is not None and not CompatibleTypes(old, func)):
                raise DocError(f'Conflicting declarations of {key}; select one build configuration')
            if(old is not None and old.definition and func.definition and old.file != func.file):
                raise DocError(f'Multiple definitions of {key}; select one build configuration')
            if(old is None or (func.definition and not old.definition)):
                self.functions[key] = func
            qualified = f'{func.file}::{func.name}'
            if(key not in self.files[qualified]):
                self.files[qualified].append(key)
        for key, func in self.functions.items():
            self.names[func.name].append(key)

    def Resolve(self, name: str):
        if('::' in name):
            keys = self.files.get(name, [])
        else:
            keys = self.names.get(name, [])
        if(len(keys) != 1):
            if(not keys):
                raise DocError(f'Unknown symbol: {name}')
            locations = ', '.join(f'{self.functions[k].file}::{self.functions[k].name}' for k in keys)
            raise DocError(f'Ambiguous symbol {name}: {locations}')
        return keys[0]

    def AddDoc(self, doc):
        key = self.Resolve(doc.name)
        if(key in self.docs):
            raise DocError(f'{doc.file}:{doc.line}: Duplicate documentation for {doc.name}')
        doc.function = self.functions[key]
        self.docs[key] = doc
        return key
