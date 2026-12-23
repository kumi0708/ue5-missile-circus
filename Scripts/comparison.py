"""Writes Reports/comparison.csv and the tables of Docs/COMPARISON.md. Python 3 standard library only.
UE5 values come from Reports/benchmarks. Unity and Web values come from the JSON files of the Unity project (read only);
pass its Reports/bench/final folder as the first argument. A value that was not measured becomes N/A."""
import csv, json, os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OTHER = sys.argv[1]
def jl(p): return json.load(open(p, encoding='utf-8-sig'))
def ue(label, scope, n, trails):
    j = jl(f'{ROOT}/Reports/benchmarks/{n}.json'); b = j['benchmark']; R = list(csv.DictReader(open(f'{ROOT}/Reports/benchmarks/{n}.csv'))); m = lambda k: sum(float(r[k]) for r in R) / len(R)
    return dict(work=label, scope=scope, trails=trails, puffs_drawn_max=max(int(r['puffs_drawn']) for r in R), fps_avg=b['average_fps'], fps_low1=b['low_1_percent_fps'], ms_p50=b['p50_ms'], ms_p95=b['p95_ms'], ms_p99=b['p99_ms'],
        cpu_ms=m('render_ms'), gpu_ms=m('gpu_ms'), ram_mb=b['memory_mb'], source=j['build']['Git commit'])
def unity(label, scope, f, trails):
    j = jl(f'{OTHER}/{f}'); r = j['runs'][0]; t = r['total']
    return dict(work=label, scope=scope, trails=trails, puffs_drawn_max=t['smoke_drawn_max'], fps_avg=t['fps_avg'], fps_low1=t['fps_low1'], ms_p50=t['ms_p50'], ms_p95=t['ms_p95'], ms_p99=t['ms_p99'], cpu_ms=t['cpu_ms'], gpu_ms=t['gpu_ms'], ram_mb=r['memory_mb'], source=j['commit'][:7])
def web(label, scope, f):
    j = jl(f'{OTHER}/{f}'); t = j['finished']
    return dict(work=label, scope=scope, trails=j['missiles'], puffs_drawn_max=j['drawn_max'], fps_avg=t['fps_avg'], fps_low1=t['fps_low1'], ms_p50=None, ms_p95=t['ms_p95'], ms_p99=t['ms_p99'], cpu_ms=None, gpu_ms=j['gpu_ms'], ram_mb=None, source='0eb21d5')
A = [web('Web', '44 s (0-44)', 'web_index.json'), unity('Unity High', '44 s (44-88)', 'window44_High_cinematic.json', 623), ue('UE5 Medium', '44 s (44-88)', 'window44-medium', 612), ue('UE5 High', '44 s (44-88)', 'window44-high', 1232)]
B = [unity('Unity High', '180 s', 'High_1920x1080_cinematic_d3d12__1.json', 2414)] + [ue(f'UE5 High run {i}', '180 s', f'high-1080p-run{i}', 3424) for i in (1, 2, 3)]
K = list(A[0]); f = lambda v, d=1: 'N/A' if v is None else v if isinstance(v, str) else f'{v:,}' if isinstance(v, int) else f'{v:,.{d}f}'
with open(f'{ROOT}/Reports/comparison.csv', 'w', newline='', encoding='utf-8') as o:
    w = csv.writer(o, lineterminator='\n'); w.writerow(K); w.writerows([['N/A' if r[k] is None else round(r[k], 3) if isinstance(r[k], float) else r[k] for k in K] for r in A + B])
def table(rows):
    H = [('作品と画質', 'work'), ('軌跡', 'trails'), ('描いた煙粒の最大', 'puffs_drawn_max'), ('平均FPS', 'fps_avg'), ('1% low', 'fps_low1'), ('p50 ms', 'ms_p50'), ('p95 ms', 'ms_p95'), ('p99 ms', 'ms_p99'), ('CPU ms', 'cpu_ms'), ('GPU ms', 'gpu_ms'), ('メモリ MB', 'ram_mb')]
    return '\n'.join(['| ' + ' | '.join(h for h, _ in H) + ' |', '|---|' + '---:|' * (len(H) - 1)] + ['| ' + ' | '.join(f(r[k], 0 if k == 'ram_mb' else 1) for _, k in H) + ' |' for r in rows])
p = f'{ROOT}/Docs/COMPARISON.md'; s = open(p, encoding='utf-8').read()
for n, r in (('A', A), ('B', B)): s = re.sub(rf'(<!-- {n} -->\n).*?(<!-- /{n} -->)', lambda m: m[1] + table(r) + '\n' + m[2], s, flags=re.S)
open(p, 'w', encoding='utf-8', newline='\n').write(s); print(s[:200]); print(table(A)); print(table(B))
