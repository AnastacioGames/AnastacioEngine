"""Compara a referencia Python (.rst de bge_types) com as tabelas Attributes[]/Methods[] do C++.

Heuristico e estatico (sem binario). Uso: python tools/check_api_docs.py
Falsos positivos conhecidos: classes cujas tabelas usam outro nome (BL_ArmatureChannel) e KX_PythonComponent (Python puro).
"""
import re,os,sys,glob,collections
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RST=R+"/source/doc/python_api/rst/bge_types"
SRC=R+"/source/source/gameengine"
doc={}; parent={}
# Texture e documentada no modulo bge.texture, nao em bge_types
EXTRA={R+"/source/doc/python_api/rst/bge.texture.rst":{"Texture"}}
for f in glob.glob(RST+"/*.rst")+list(EXTRA):
    cur=None; cont=False
    for l in open(f,encoding="utf8",errors="ignore"):
        m=re.match(r"\.\. class:: (\w+)(?:\((\w+)\))?",l)
        if m:
            cur=m.group(1)
            if f in EXTRA and cur not in EXTRA[f]: cur=None; continue
            parent[cur]=m.group(2); doc.setdefault(cur,set()); continue
        m=re.match(r"\s+\.\. (?:attribute|data|method|classmethod|staticmethod):: (\w+)",l)
        if m and cur: doc[cur].add(m.group(1)); cont=True; continue
        # nomes extras do mesmo bloco (sintaxe do Sphinx: um nome por linha, alinhados)
        m=re.match(r"\s+(\w+)\s*$",l)
        if m and cur and cont: doc[cur].add(m.group(1)); continue
        cont=False
# C++ : scan every file, find "Class::Attributes[]" / "Class::Methods[]" blocks
cpp=collections.defaultdict(set)
for dp,_,fs in os.walk(SRC):
    for fn in fs:
        if not fn.endswith((".cpp",".h")): continue
        t=open(os.path.join(dp,fn),encoding="utf8",errors="ignore").read()
        t=re.sub(r"(?m)^\s*//.*$","",t); t=re.sub(r"/\*[^\n]*?\*/","",t)  # ignora itens comentados
        for m in re.finditer(r"(\w+)::(Attributes|Methods)\[\]\s*=\s*\{(.*?)\n\};",t,re.S):
            c=m.group(1); b=m.group(3)
            if m.group(2)=="Attributes":
                for n in re.findall(r'EXP_PYATTRIBUTE_\w+\(\s*"(\w+)"',b)+re.findall(r'PYATTRIBUTE\w*\(\s*"(\w+)"',b): cpp[c].add(n)
                for n in re.findall(r"\{\s*\"(\w+)\"\s*,\s*EXP_PYATTRIBUTE_TYPE_",b): cpp[c].add(n)
            else:
                for n in re.findall(r"EXP_PYMETHODTABLE\w*\(\s*\w+\s*,\s*(\w+)",b): cpp[c].add(n)
                for n in re.findall(r'\{\s*"(\w+)"',b): cpp[c].add(n)
        # py get/set attribute defs via PyGetSetDef
        for m in re.finditer(r"(\w+)::(\w*[Gg]etset\w*|Attributes)\[\]",t): pass
# nome da classe no C++ -> nome que o runtime expoe (tp_name)
ALIAS={"EXP_BaseListValue":"EXP_ListValue","EXP_BaseListWrapper":"EXP_ListWrapper"}
for a,b in ALIAS.items():
    if a in cpp: cpp[b]|=cpp.pop(a)
def chain(c):
    out=[];
    while c and c not in out: out.append(c); c=parent.get(c)
    return out
miss=[];undoc=[]
for c in sorted(doc):
    allcpp=set().union(*[cpp.get(x,set()) for x in chain(c)])
    alldoc=set().union(*[doc.get(x,set()) for x in chain(c)])
    if not cpp.get(c) and c not in cpp: 
        miss.append((c,"SEM TABELA C++",[])); continue
    d=sorted(doc[c]-allcpp); u=sorted(cpp[c]-alldoc)
    if d: miss.append((c,"doc sem C++",d))
    if u: undoc.append((c,u))
print("== documentado mas nao achado no C++ (heuristico)")
for c,k,l in miss: print(c,k,l)
print("\n== no C++ mas sem doc")
for c,l in undoc: print(c,l)
print("\nclasses C++ com tabela sem .rst:",sorted(set(cpp)-set(doc)))
