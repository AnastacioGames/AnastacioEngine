"""Scan estatico de traducao sem o binario da engine (roda com python3 comum).

    python tools/tests/web_profile/i18n_scan_static.py [saida.json]

Le com ast os .py de startup/ e dos addons Range/Anastacio (label/operator/prop text=, bl_label, bl_description,
name/description de bpy.props e itens de EnumProperty) e confere cada texto nos catalogos de range_web
(translations.py) e nos .po do Blender. Nao ve textos montados em tempo de execucao nem contexto (text_ctxt).
Nomes proprios e codigos (PNG, GitHub, drawClonesOptimize) aparecem como faltando e podem ser ignorados.
Complementa i18n_scan_labels.py / i18n_audit.py, que precisam do editor.
"""
import ast, os, sys, re, importlib.util, types, collections
ROOT=os.path.abspath(os.path.join(os.path.dirname(__file__),"..","..","..","source","release"))
sys.path.insert(0, ROOT+"/scripts/modules")
import range_web.translations as T
d=T.translations_dict
def po(path):
    out=set(); cur=None; ids={}
    txt=open(path,encoding="utf-8").read()
    for m in re.finditer(r'(?:msgctxt "((?:[^"\\]|\\.)*)"\n)?msgid ((?:"(?:[^"\\]|\\.)*"\n)+)msgstr ((?:"(?:[^"\\]|\\.)*"\n)+)',txt):
        j=lambda s:"".join(re.findall(r'"((?:[^"\\]|\\.)*)"',s)).encode().decode('unicode_escape').encode('latin1').decode('utf-8','replace')
        if j(m.group(3)).strip(): out.add(j(m.group(2)))
    return out
POS={"pt_BR":po(ROOT+"/datafiles/locale/po/pt_BR.po"),"es":po(ROOT+"/datafiles/locale/po/es.po"),"ru_RU":po(ROOT+"/datafiles/locale/po/ru.po")}
METHODS={"label","operator","prop","props_enum","prop_enum","prop_menu_enum","menu","operator_menu_enum","operator_enum","prop_search","popover"}
PROPS={"BoolProperty","IntProperty","FloatProperty","StringProperty","EnumProperty","FloatVectorProperty","IntVectorProperty","PointerProperty","CollectionProperty","BoolVectorProperty"}
def lit(n): return n.value if isinstance(n,ast.Constant) and isinstance(n.value,str) else None
def scan(path):
    try:
        import warnings; warnings.simplefilter("ignore"); tree=ast.parse(open(path,encoding="utf-8").read())
    except Exception: return
    for n in ast.walk(tree):
        if isinstance(n,ast.Assign) and len(n.targets)==1 and isinstance(n.targets[0],ast.Name) and n.targets[0].id in("bl_label","bl_description"):
            s=lit(n.value); 
            if s: yield n.lineno,s
        if not isinstance(n,ast.Call): continue
        f=n.func; name=f.attr if isinstance(f,ast.Attribute) else (f.id if isinstance(f,ast.Name) else None)
        kw={k.arg:k.value for k in n.keywords if k.arg}
        if name in METHODS:
            if "translate" in kw and isinstance(kw["translate"],ast.Constant) and kw["translate"].value is False: continue
            s=lit(kw["text"]) if "text" in kw else (lit(n.args[0]) if name=="label" and n.args else None)
            if s: yield n.lineno,s
        if name in PROPS:
            for k in("name","description"):
                if k in kw and lit(kw[k]): yield n.lineno,lit(kw[k])
            if name=="EnumProperty" and "items" in kw and isinstance(kw["items"],(ast.List,ast.Tuple)):
                for e in kw["items"].elts:
                    if isinstance(e,ast.Tuple) and len(e.elts)>=3:
                        for x in e.elts[1:3]:
                            if lit(x): yield n.lineno,lit(x)
S=ROOT+"/scripts"
files=[os.path.join(dp,f) for base in ("startup","modules","addons") for dp,_,fs in os.walk(os.path.join(S,base))
       for f in fs if f.endswith(".py") and "translations_" not in f
       and (base=="startup" or os.path.relpath(dp,os.path.join(S,base)).split(os.sep)[0].lower().startswith(("range","anastacio"))
            or f.lower().startswith(("range","anastacio")))]
# Argumentos depois do JSON: nomes de addons (pasta ou .py) para varrer no lugar do padrao.
if len(sys.argv)>2:
    files=[os.path.join(dp,f) for a in sys.argv[2:] for dp,_,fs in os.walk(os.path.join(S,"addons",a))
           for f in fs if f.endswith(".py")] + [os.path.join(S,"addons",a) for a in sys.argv[2:]
           if a.endswith(".py")]
miss=collections.defaultdict(lambda: collections.defaultdict(list))
for p in files:
    for ln,s in scan(p):
        if not re.search(r"[A-Za-z]{2}",s) or not s.strip(): continue
        for lang in ("pt_BR","es","ru_RU"):
            if ("*",s) in d[lang] or s in POS[lang]: continue
            miss[lang][s].append(f"{os.path.relpath(p,ROOT)}:{ln}")
for lang in miss: print(lang,len(miss[lang]))
import json
if len(sys.argv)>1: json.dump({l:dict(v) for l,v in miss.items()},open(sys.argv[1],"w",encoding="utf-8"),ensure_ascii=False,indent=1)
