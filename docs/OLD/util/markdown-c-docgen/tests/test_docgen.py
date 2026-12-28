import importlib.util
import json
import tempfile
import unittest
from pathlib import Path

from build import LoadSymbols
from model import Function, Parameter, DocError
from scanner import GetCompilerArgs, ScanFunctions
from parser import ParseDocs
from registry import Registry
from validator import ValidateDoc
from renderer import WriteDocs

HERE = Path(__file__).resolve().parents[1]


def MakeFunction(name, file='client.c', internal=False, definition=True):
    return Function(name, 'void', [Parameter('Client *', 'c')],
                    f'void {name}(Client *c);', file, 1, internal, definition)


class DocGenTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.content = self.root / 'content'
        self.output = self.root / 'docs'
        self.content.mkdir()

    def tearDown(self):
        self.temp.cleanup()

    def MakeDocs(self, text, functions):
        (self.content / 'client.md').write_text(text)
        registry = Registry(functions)
        for doc in ParseDocs(self.content):
            registry.AddDoc(doc)
            ValidateDoc(doc)
        return registry

    def test_parser_and_renderer(self):
        registry = self.MakeDocs('''# focus
-- c?: Candidate.
-- see: focusrealize
Calls focusrealize() or [[focusrealize]].

## Example
```c
-- invalid fake directive
# not_a_symbol
focusrealize();
```

# focusrealize
-- c!: Candidate.
''', [MakeFunction('focus'), MakeFunction('focusrealize')])
        self.assertEqual(WriteDocs(registry, self.output), 2)
        file = self.output / 'reference/client/focus.md'
        page = file.read_text()
        self.assertIn('May be `NULL`.', page)
        self.assertIn('[`focusrealize()`](focusrealize.md)', page)
        self.assertIn('[`focusrealize`](focusrealize.md)', page)
        self.assertIn('-- invalid fake directive\n# not_a_symbol\nfocusrealize();', page)
        self.assertLess(page.index('## Parameters'), page.index('## Example'))
        self.assertTrue(json.loads((self.output/'.vitepress/sidebar.json').read_text()))

    def test_ambiguous_and_duplicate(self):
        funcs = [MakeFunction('focus', 'a.c', True), MakeFunction('focus', 'b.c', True)]
        registry = Registry(funcs)
        with self.assertRaises(DocError):
            registry.Resolve('focus')
        self.assertEqual(registry.Resolve('a.c::focus'), 'a.c::focus')
        with self.assertRaises(DocError):
            self.MakeDocs('# a.c::focus\n# a.c::focus\n', funcs)
        # Both are documented with distinct generated paths.
        reg = self.MakeDocs('# a.c::focus\n-- c!: A\n# b.c::focus\n-- c!: B\n', funcs)
        self.assertEqual(WriteDocs(reg, self.output), 2)

    def test_bad_parameter(self):
        with self.assertRaises(DocError):
            self.MakeDocs('# focus\n-- client?: typo\n', [MakeFunction('focus')])

    def test_declaration_merge(self):
        decl = MakeFunction('focus', 'client.h', False, False)
        definition = MakeFunction('focus')
        registry = Registry([decl, definition])
        self.assertIs(registry.functions['focus'], definition)
        definition.return_type = 'int'
        with self.assertRaises(DocError):
            Registry([decl, definition])

    def test_bad_link_and_handwritten_protection(self):
        registry = self.MakeDocs('# focus\n-- c?: candidate\n[[missing]]\n', [MakeFunction('focus')])
        with self.assertRaises(DocError):
            WriteDocs(registry, self.output)
        self.assertFalse(self.output.exists())
        registry = self.MakeDocs('# focus\n-- c?: candidate\n', [MakeFunction('focus')])
        file = self.output/'reference/client/focus.md'
        file.parent.mkdir(parents=True)
        file.write_text('Handwritten')
        with self.assertRaises(DocError):
            WriteDocs(registry, self.output)
        self.assertEqual(file.read_text(), 'Handwritten')

    def test_compile_flags(self):
        source = self.root/'client.c'
        args = GetCompilerArgs({'arguments': ['ccache','cc','-Iinc','-DDEBUG','-std=c99','-c','client.c','-o','client.o','-MMD','-MF','client.d']},source,self.root)
        self.assertEqual(args, ['-Iinc','-DDEBUG','-std=c99'])

    def test_unmatched_fence(self):
        with self.assertRaises(DocError):
            self.MakeDocs('# focus\n```c\n...', [MakeFunction('focus')])

    def test_offline_example(self):
        registry = Registry(LoadSymbols(HERE/'example/symbols.json'))
        for doc in ParseDocs(HERE/'content'):
            registry.AddDoc(doc)
            self.assertFalse(ValidateDoc(doc))
        self.assertEqual(WriteDocs(registry, self.output), 2)
        self.assertEqual(len(list(self.output.rglob('*.md'))), 2)

    @unittest.skipUnless(importlib.util.find_spec('clang'), 'libclang bindings not installed')
    def test_real_clang(self):
        funcs = ScanFunctions(HERE/'example/compile_commands.json', HERE/'example')
        registry = Registry(funcs)
        self.assertEqual(len(registry.functions), 3)
        self.assertEqual(registry.functions['focus'].params[0].type, 'Client *')
        self.assertTrue(registry.functions['client.c::isfocused'].internal)
        for doc in ParseDocs(HERE/'content'):
            registry.AddDoc(doc)
            self.assertFalse(ValidateDoc(doc))
        self.assertEqual(WriteDocs(registry, self.output), 2)


if __name__ == '__main__':
    unittest.main()
