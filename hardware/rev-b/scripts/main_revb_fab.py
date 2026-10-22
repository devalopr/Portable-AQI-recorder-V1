"""Rev B main board: JLCPCB order package in ../main/fab/ (run with any Python 3; needs kicad-cli).

  gerbers/          Gerbers (Protel extensions, soldermask subtracted from silkscreen) and Excellon drill
                    files (PTH and NPTH separate, oval holes as routed slots), plus drill maps.
  AQI_Main-gerbers.zip   the folder above, zipped for upload.
  jlc-bom.csv       Comment, Designator, Footprint, LCSC Part #: fitted parts with an LCSC code only
                    (test points and DNP parts left out).
  jlc-cpl.csv       Designator, Mid X, Mid Y, Layer, Rotation: same parts as the BOM, in JLC's convention.
  placement-check.txt   how each part's JLC rotation and centre were found.

JLC places its own (EasyEDA) footprint for each LCSC part, at the CPL centre and rotation, and reads
bottom-side rotations as seen from below (KiCad's are mirrored). EasyEDA footprints often have a different
origin or 0-degree orientation from KiCad's. So the CPL is not KiCad's position file: for every part, the
EasyEDA footprint (cached in ../main/lib/jlc-footprints.json; `--fetch` refreshes it) is fitted onto the
real pads on the board, and the rotation and centre that land every numbered pad on its KiCad pad are
written. The script stops if any part fits worse than 0.5 mm.
"""
from pathlib import Path
import csv, json, math, shutil, subprocess, sys, zipfile

ROOT = Path(__file__).resolve().parents[1] / 'main'
PCB, SCH = ROOT / 'AQI_Main.kicad_pcb', ROOT / 'AQI_Main.kicad_sch'
FAB = ROOT / 'fab'
K = '/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli'
KPY = '/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/3.9/bin/python3.9'
JLC_FP = ROOT / 'lib' / 'jlc-footprints.json'
# EasyEDA numbers the tact switch's four pads 1-4; KiCad numbers the two pairs 1 and 2.
PAD_ALIAS = {'C318884': {'1': '1', '2': '1', '3': '2', '4': '2'}}
MAX_FIT = 0.5                                   # mm
LAYERS = 'F.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts'


def run(*args):
    subprocess.run([K, *args], check=True, capture_output=True)


DUMP = r"""
import pcbnew, json, sys
b = pcbnew.LoadBoard(sys.argv[1])
json.dump({fp.GetReference(): {'x': pcbnew.ToMM(fp.GetPosition().x), 'y': -pcbnew.ToMM(fp.GetPosition().y),
    'bottom': fp.IsFlipped(), 'rot': fp.GetOrientationDegrees(),
    'pads': [[p.GetNumber(), pcbnew.ToMM(p.GetPosition().x), -pcbnew.ToMM(p.GetPosition().y)] for p in fp.Pads()]}
    for fp in b.GetFootprints()}, sys.stdout)
"""


def fetch(codes):
    lib = json.loads(JLC_FP.read_text()) if JLC_FP.exists() else {}
    for c in sorted(codes):
        r = subprocess.run(['curl', '-s', '-m', '30', f'https://easyeda.com/api/products/{c}/components?version=6.4.19.5'],
                           check=True, capture_output=True).stdout
        pk = json.loads(r)['result']['packageDetail']
        lib[c] = {'title': pk['title'], 'origin': [pk['dataStr']['head']['x'], pk['dataStr']['head']['y']],
                  'pads': [x for x in pk['dataStr']['shape'] if x.startswith('PAD~')]}
    JLC_FP.write_text(json.dumps(lib, indent=1))


def jlc_place(board, lcsc, lib):
    """JLC rotation and centre for one footprint: fit the EasyEDA pads onto the board pads.

    JLC model (y up): a top part's pad lands at C + R(rho)(ex, ey); a bottom part is seen from below, so in
    that view (x negated) its pad lands at (-Cx, Cy) + R(rho)(ex, ey)."""
    e = lib[lcsc]; ox, oy = map(float, e['origin']); alias = PAD_ALIAS.get(lcsc, {})
    ep = [(alias.get(t[8], t[8]), (float(t[2]) - ox) * .254, -(float(t[3]) - oy) * .254)
          for t in (p.split('~') for p in e['pads'])]
    bot = board['bottom']
    kp = [(n, -x if bot else x, y) for n, x, y in board['pads'] if n and any(m == n for m, *_ in ep)]
    best = None
    for rho in (0, 90, 180, 270):
        c_, s_ = round(math.cos(math.radians(rho))), round(math.sin(math.radians(rho)))
        tp = [(n, x * c_ - y * s_, x * s_ + y * c_) for n, x, y in ep]
        for n0, kx, ky in kp:
            for m, ex, ey in tp:
                if m != n0:
                    continue
                d = [min(((x2 + kx - ex - x, y2 + ky - ey - y) for m2, x2, y2 in tp if m2 == n),
                         key=lambda v: math.hypot(*v)) for n, x, y in kp]
                mx, my = sum(v[0] for v in d) / len(d), sum(v[1] for v in d) / len(d)
                err = max(math.hypot(v[0] - mx, v[1] - my) for v in d)
                if best is None or err < best[0] - 1e-6:
                    best = (err, rho, kx - ex - mx, ky - ey - my)
    err, rho, cx, cy = best
    return rho, (-cx if bot else cx), cy, err


def main():
    g = FAB / 'gerbers'
    shutil.rmtree(g, ignore_errors=True)
    g.mkdir(parents=True)
    run('pcb', 'export', 'gerbers', '-o', str(g), '-l', LAYERS, '--subtract-soldermask', '--check-zones', str(PCB))
    run('pcb', 'export', 'drill', '-o', str(g) + '/', '--format', 'excellon', '--excellon-units', 'mm',
        '--excellon-oval-format', 'route', '--excellon-separate-th', '--generate-map', '--map-format', 'gerberx2',
        str(PCB))
    with zipfile.ZipFile(FAB / 'AQI_Main-gerbers.zip', 'w', zipfile.ZIP_DEFLATED) as z:
        for f in sorted(g.iterdir()):
            z.write(f, f.name)

    tmp = FAB / '_bom.csv'
    run('sch', 'export', 'bom', '--fields', 'Value,Reference,Footprint,LCSC,${DNP}',
        '--labels', 'Comment,Designator,Footprint,LCSC,DNP', '--group-by', 'Value,Footprint,LCSC,${DNP}',
        '--exclude-dnp', '-o', str(tmp), str(SCH))
    rows = [r for r in csv.DictReader(open(tmp)) if r['LCSC'].strip()]
    tmp.unlink()
    def expand(designators):                          # KiCad groups runs as R1-R4; JLC wants each one
        out = []
        for part in (x.strip() for x in designators.split(',')):
            if '-' in part:
                a, b = part.split('-')
                prefix = a.rstrip('0123456789')
                out += [f'{prefix}{n}' for n in range(int(a[len(prefix):]), int(b[len(prefix):]) + 1)]
            elif part:
                out.append(part)
        return out
    fitted = set()
    with open(FAB / 'jlc-bom.csv', 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['Comment', 'Designator', 'Footprint', 'LCSC Part #'])
        for r in rows:
            refs = expand(r['Designator'])
            fitted.update(refs)
            w.writerow([r['Comment'], ','.join(refs), r['Footprint'].split(':')[-1], r['LCSC']])

    lcsc_of = {ref: r['LCSC'] for r in rows for ref in expand(r['Designator'])}
    if '--fetch' in sys.argv or not JLC_FP.exists():
        fetch(set(lcsc_of.values()))
    lib = json.loads(JLC_FP.read_text())
    missing = set(lcsc_of.values()) - set(lib)
    if missing:
        sys.exit(f'No JLC footprint cached for {sorted(missing)}: run with --fetch')
    board = json.loads(subprocess.run([KPY, '-c', DUMP, str(PCB)], check=True, capture_output=True, text=True).stdout)
    report, bad = [], []
    with open(FAB / 'jlc-cpl.csv', 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['Designator', 'Mid X', 'Mid Y', 'Layer', 'Rotation'])
        key = lambda r: (r.rstrip('0123456789'), int(r[len(r.rstrip('0123456789')):]))
        for ref in sorted(fitted, key=key):
            b = board[ref]
            rho, x, y, err = jlc_place(b, lcsc_of[ref], lib)
            w.writerow([ref, f'{x:.3f}mm', f'{y:.3f}mm', 'Bottom' if b['bottom'] else 'Top', f'{rho:.0f}'])
            report.append(f"{ref:5} {'Bottom' if b['bottom'] else 'Top':6} KiCad {b['rot'] % 360:5.0f}  JLC {rho:3}  "
                          f"centre moved {x - b['x']:+.2f},{y - b['y']:+.2f} mm  worst pad {err:.2f} mm  "
                          f"{lcsc_of[ref]} {lib[lcsc_of[ref]]['title']}")
            if err > MAX_FIT:
                bad.append(ref)
    (FAB / 'placement-check.txt').write_text(
        'JLC placement: rotation and centre of each part, found by fitting JLC\'s EasyEDA footprint onto the\n'
        'KiCad pads (main_revb_fab.py). Bottom rotations are as seen from below. "worst pad" is the largest\n'
        'distance between a JLC pad centre and its KiCad pad centre (pad size differences show up here).\n\n'
        + '\n'.join(report) + '\n')
    print(f'{len(rows)} BOM lines, {len(fitted)} placed parts; see fab/placement-check.txt')
    if bad:
        sys.exit(f'JLC footprint does not fit the board pads for {bad}')

if __name__ == '__main__':
    main()
