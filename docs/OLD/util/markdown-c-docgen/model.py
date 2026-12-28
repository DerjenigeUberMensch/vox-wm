# Data types shared by the scanner and documentation parser.
class Parameter:
    def __init__(self, type_name: str, name: str):
        self.type = type_name
        self.name = name


class Function:
    def __init__(self, name: str, return_type: str, params: list[Parameter],
                 signature: str, file: str, line: int, internal: bool = False,
                 definition: bool = True, variadic: bool = False, canonical: str = ''):
        self.name = name
        self.return_type = return_type
        self.params = params
        self.signature = signature
        self.file = file
        self.line = line
        self.internal = internal
        self.definition = definition
        self.variadic = variadic
        self.canonical = canonical


class Doc:
    def __init__(self, name: str, section: str, file: str, line: int):
        self.name = name
        self.section = section
        self.file = file
        self.line = line
        self.description = ''
        self.directives = []
        self.params = {}
        self.fields = {}
        self.flags = set()
        self.function = None
        self.path = None


class DocError(Exception):
    pass
