"""Turns Reports/benchmarks/*.json and *.csv into a frame-time chart and Markdown tables. Python 3 standard library only.
Every number comes from a file written by the app; a missing file gives N/A."""
import csv, json, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); B = os.path.join(ROOT, 'Reports', 'benchmarks')
CH = [(0, 20, 'Prelude'), (20, 50, 'Swarm'), (50, 80, 'Breakthrough'), (80, 110, 'Counterpoint'), (110, 150, 'Ascension'), (150, 175, 'Infinity'), (175, 180, 'Epilogue')]
def load(n):
    p = os.path.join(B, n + '.json')
    return json.load(open(p, encoding='utf-8-sig')) if os.path.exists(p) else None
def rows(n):
    p = os.path.join(B, n + '.csv'); return list(csv.DictReader(open(p, encoding='utf-8-sig'))) if os.path.exists(p) else []
def table(names):
    print('| 条件 | 平均FPS | 1% low | p50 ms | p95 ms | p99 ms | GPU p50 ms | メモリ MB |\n|---|---:|---:|---:|---:|---:|---:|---:|')
    for label, n in names:
        j = load(n); b = j and j['benchmark']
        print(f"| {label} | " + (' | '.join(f'{b[k]:.{d}f}' for k, d in [('average_fps', 1), ('low_1_percent_fps', 1), ('p50_ms', 1), ('p95_ms', 1), ('p99_ms', 1), ('gpu_p50_ms', 1), ('memory_mb', 0)]) if b else ' | '.join(['N/A'] * 7)) + ' |')
def chapters(n):
    print('| 章 | 平均FPS | GPU ms | 描画スレッド ms | 描いた煙粒の最大 |\n|---|---:|---:|---:|---:|'); R = rows(n)
    for a, b, name in CH:
        s = [r for r in R if a <= float(r['demo_time']) < b]; m = lambda k: sum(float(r[k]) for r in s) / len(s)
        print(f"| {name} | {1000 / m('frame_ms'):.1f} | {m('gpu_ms'):.1f} | {m('render_ms'):.1f} | {max(int(r['puffs_drawn']) for r in s):,} |")
def chart(names, out):
    W, H, L, T, PW, PH, top = 1100, 420, 60, 50, 1010, 300, 25.0
    x = lambda t: L + PW * t / 180; y = lambda v: T + PH * (1 - min(v, top) / top)
    s = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" font-family="Segoe UI, sans-serif"><rect width="{W}" height="{H}" fill="#ffffff"/>',
         f'<text x="{L}" y="28" font-size="17" font-weight="600" fill="#1c2430">Frame time over the film (ms, lower is better) - High, 1920x1080, RTX 2060, average of {len(names)} runs</text>']
    for i, (a, b, n) in enumerate(CH):
        s.append(f'<rect x="{x(a):.1f}" y="{T}" width="{x(b) - x(a):.1f}" height="{PH}" fill="{"#f3f5f8" if i % 2 else "#fafbfc"}"/>')
        s.append(f'<text x="{(x(a) + x(b)) / 2:.1f}" y="{T + PH + (36 if n == "Epilogue" else 20)}" font-size="13" text-anchor="middle" fill="#4a5568">{n}</text>')
    for v in (5, 10, 15, 20, 25): s.append(f'<line x1="{L}" x2="{L + PW}" y1="{y(v)}" y2="{y(v)}" stroke="#d8dde5"/><text x="{L - 8}" y="{y(v) + 4}" font-size="12" text-anchor="end" fill="#4a5568">{v}</text>')
    s.append(f'<line x1="{L}" x2="{L + PW}" y1="{y(16.667):.1f}" y2="{y(16.667):.1f}" stroke="#b45309" stroke-dasharray="6 4"/><text x="{L + PW - 6}" y="{y(16.667) - 6:.1f}" font-size="12" text-anchor="end" fill="#b45309">60 FPS (16.7 ms)</text>')
    R = [rows(n) for n in names]
    for key, col, name, lx in (('frame_ms', '#2563eb', 'Frame', L), ('gpu_ms', '#0f9d76', 'GPU', L + 90)):
        bins = {}
        for r in R:
            for q in r: bins.setdefault(int(float(q['demo_time']) // 1), []).append(float(q[key]))
        s.append(f'<polyline fill="none" stroke="{col}" stroke-width="2" points="' + ' '.join(f'{x(t + .5):.1f},{y(sum(v) / len(v)):.1f}' for t, v in sorted(bins.items()) if t < 180) + '"/>')
        s.append(f'<rect x="{lx}" y="{H - 22}" width="14" height="4" fill="{col}"/><text x="{lx + 20}" y="{H - 16}" font-size="13" fill="#1c2430">{name}</text>')
    open(out, 'w', encoding='utf-8', newline='\n').write('\n'.join(s) + '\n</svg>\n')
if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8'); runs = [f'high-1080p-run{i}' for i in (1, 2, 3)]
    table([(f'High 1080p {i}回目', n) for i, n in enumerate(runs, 1)] + [('Low 1080p', 'low-1080p'), ('Medium 1080p', 'medium-1080p'), ('Ultra 1080p', 'ultra-1080p'), ('High 1440p', 'high-1440p')]); print(); chapters(runs[0])
    if all(rows(n) for n in runs): chart(runs, os.path.join(ROOT, 'Docs', 'Images', 'performance.svg'))
