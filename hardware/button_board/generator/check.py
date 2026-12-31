"""Rule check of the board, and the board's connections against the schematic's. Stops with an error if either fails."""
import collections, os, re, subprocess, sys, tempfile
import pcbnew
base = sys.argv[1]
board = pcbnew.LoadBoard(base + '.kicad_pcb')
tmp = tempfile.mkdtemp()
pcbnew.WriteDRCReport(board, tmp + '/drc.txt', pcbnew.EDA_UNITS_MILLIMETRES, True)
rep = open(tmp + '/drc.txt').read()
errors = [m for m in re.findall(r'^\[[\s\S]*?(?=^\[|^\*\*)', rep, re.M) if 'Severity: error' in m]
print('rule check:', dict(collections.Counter(re.findall(r'^\[(\w+)\]', rep, re.M))), '| errors:', len(errors))
for e in errors[:10]: print(e.strip())
loose = int(re.search(r'Found (\d+) unconnected', rep).group(1))

subprocess.run(['kicad-cli', 'sch', 'export', 'netlist', '--format', 'kicadsexpr', '-o', tmp + '/n.net', base + '.kicad_sch'],
               check=True, stdout=subprocess.DEVNULL)
net = open(tmp + '/n.net').read()
sch = {}
for blk in re.split(r'\(net \(code', net)[1:]:
    name = re.search(r'\(name "([^"]*)"\)', blk).group(1)
    for ref, pin in re.findall(r'\(node \(ref "([^"]+)"\) \(pin "([^"]+)"\)', blk): sch[ref, pin] = name
pcb = {(f.GetReference(), p.GetNumber()): p.GetNetname() for f in board.GetFootprints() for p in f.Pads() if p.GetNumber()}
wrong = {k: (sch.get(k), pcb.get(k)) for k in set(sch) | set(pcb) if sch.get(k) != pcb.get(k)}
print(f'pins in the schematic: {len(sch)} | on the board: {len(pcb)} | different: {len(wrong)} | unconnected: {loose}')
for k, v in list(wrong.items())[:10]: print(k, v)
sys.exit(1 if errors or wrong or loose else 0)
