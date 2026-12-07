# Regenere la table darkSpecs de Source/Core/Presets.cpp a partir de tools/dark_bank.txt
# (une ligne par son : CATEGORIE|NOM|description)
import re, os
here = os.path.dirname(os.path.abspath(__file__))
rows = []
for l in open(os.path.join(here, 'dark_bank.txt')):
    l = l.rstrip('\n')
    if not l.strip(): continue
    cat, name, spec = l.split('|', 2)
    rows.append('            { "%s", "%s", "%s" },' % (cat, name, spec.replace('"', '')))
p = os.path.join(here, '..', 'Source', 'Core', 'Presets.cpp')
s = open(p).read()
a = s.index('const DarkSpec darkSpecs[] =')
a = s.index('{\n', a) + 2
b = s.index('\n        };', a)
s = s[:a] + '\n'.join(rows) + s[b:]
open(p, 'w').write(s)
print(len(rows), 'sons')
