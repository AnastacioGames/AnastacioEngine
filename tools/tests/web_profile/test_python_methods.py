"""Metodos Python do motor: a macro da tabela tem de casar com a da declaracao.

No PC uma diferenca passa despercebida; no WebAssembly o jogo cai com "function signature mismatch".
"""
import os
import re
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "source", "source", "gameengine")
COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)
DECL = re.compile(r"\bEXP_PYMETHOD(?:_DOC)?(_VARARGS|_NOARGS|_O)?\s*\(\s*(\w+)\s*,\s*(\w+)")
TABLE = re.compile(r"\bEXP_PYMETHODTABLE(_VARARGS|_NOARGS|_O|_KEYWORDS)?\s*\(\s*(\w+)\s*,\s*(\w+)")


def arity(kind):
    return 2 if kind in ("_VARARGS", "_NOARGS", "_O") else 3


class MethodTableTests(unittest.TestCase):
    def test_table_matches_declaration(self):
        declared, table = {}, []
        for folder, _, names in os.walk(ROOT):
            for name in names:
                if not name.endswith((".h", ".cpp")) or name == "EXP_PyObjectPlus.h":
                    continue
                with open(os.path.join(folder, name), encoding="utf-8", errors="replace") as f:
                    text = COMMENT.sub("", f.read())
                declared.update({(m[2], m[3]): m[1] for m in DECL.finditer(text)})
                table += [(m[2], m[3], m[1]) for m in TABLE.finditer(text)]
        self.assertGreater(len(table), 100)
        wrong = ["%s.%s" % (c, f) for c, f, kind in table
                 if (c, f) in declared and arity(declared[(c, f)]) != arity(kind)]
        self.assertEqual(wrong, [])


if __name__ == "__main__":
    unittest.main()
