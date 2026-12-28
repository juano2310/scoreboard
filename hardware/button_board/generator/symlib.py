import re
LIB = '/usr/share/kicad/symbols'

def sexpr_block(s, start):
    """Return the balanced (...) block starting at index start."""
    depth = 0; i = start; instr = False
    while i < len(s):
        c = s[i]
        if instr:
            if c == '\\': i += 2; continue
            if c == '"': instr = False
        else:
            if c == '"': instr = True
            elif c == '(': depth += 1
            elif c == ')':
                depth -= 1
                if depth == 0: return s[start:i + 1]
        i += 1
    raise ValueError('unbalanced')

def get_symbol(lib, name):
    s = open(f'{LIB}/{lib}.kicad_sym').read()
    i = s.index(f'(symbol "{name}"')
    blk = sexpr_block(s, i)
    if '(extends' in blk[:300]:
        raise ValueError(f'{lib}:{name} extends another symbol')
    return blk.replace(f'(symbol "{name}"', f'(symbol "{lib}:{name}"', 1)

def pins(lib, name):
    blk = get_symbol(lib, name)
    out = {}
    for m in re.finditer(r'\(pin \w+ \w+\s*\(at ([-\d\.]+) ([-\d\.]+) (\d+)\)\s*\(length ([\d\.]+)\)[\s\S]*?\(name "([^"]*)"[\s\S]*?\(number "([^"]*)"', blk):
        x, y, a, l, nm, num = m.groups()
        out[num] = (float(x), float(y), int(a), nm)
    return out
