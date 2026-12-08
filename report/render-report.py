import html
import json
import math
from pathlib import Path

report = Path(__file__).resolve().parent
state = json.loads((report / 'session.json').read_text())
exps = [json.loads(p.read_text()) for p in sorted(report.glob('experiments/*/meta.json'))]
base = exps[0]['metric']
E = html.escape
def timing(run, name):
    log = (report / 'measurements' / f'{run}-{name}.log').read_text()
    return dict(line.split('=', 1) for line in log.splitlines() if '=' in line)

def load_time(run, name):
    return float(timing(run, name)['primary_metric'])

def rows_for_matched_runs():
    for name in ('eixoy', 'voron'):
        old = math.sqrt(load_time('final-geometry-base-1', name) * load_time('final-geometry-base-2', name))
        control = math.sqrt(load_time('serial-control-1', name) * load_time('serial-control-2', name))
        new = math.sqrt(load_time('serial-exp32-1', name) * load_time('serial-exp32-2', name))
        yield (f'<tr><td>{name}</td><td>{old:.2f}</td><td>{control:.2f}</td>'
               f'<td>{new:.2f}</td><td>{(new/control-1)*100:+.1f}%</td></tr>')

def rows_for_parallel_runs():
    for name in ('eixoy', 'voron'):
        control = math.sqrt(load_time('parallel-exp32-1', name) * load_time('parallel-exp32-2', name))
        parallel = math.sqrt(load_time('parallel-exp35-1', name) * load_time('parallel-exp35-2', name))
        final = math.sqrt(load_time('036-1', name) * load_time('036-2', name))
        yield (f'<tr><td>{name}</td><td>{control:.2f}</td><td>{parallel:.2f}</td>'
               f'<td>{(parallel/control-1)*100:+.1f}%</td><td>{final:.2f}</td></tr>')

def cell(value):
    return '—' if value is None else f'{value:.2f}'

def reader_summary():
    final = next(m for m in exps if m['exp'] == 56)['paired']
    eixoy = final['variant']['eixoy']
    voron = final['variant']['voron']
    rows = []
    for name in ('eixoy', 'voron'):
        old, new = final['control'][name], final['variant'][name]
        rows.append(f'<tr><td>{name}</td><td>{old["read_s"]:.2f} → {new["read_s"]:.2f}</td>'
                    f'<td>{old["primary_metric"]:.2f} → {new["primary_metric"]:.2f}</td></tr>')
    return ('<h2>Parallel STEP reader</h2><p>Matched ABBA, one import on twelve physical cores. '
            'Parse complete top-level data statements independently; assemble records in file order '
            'before resolving references. Small files, caller streams, scoped data and parser errors '
            'use the original path. Avoid copying the input into individual workers.</p>'
            '<table><tr><th>Input</th><th>Read (s)</th><th>Read + transfer (s)</th></tr>'
            + ''.join(rows) + '</table>'
            '<p>Against the separate original one-core measurements, the wall-clock gains are '
            f'{14.16/eixoy["primary_metric"]:.2f}× and {98.41/voron["primary_metric"]:.2f}×. '
            'Both geometry and XCAF fingerprints match. The reader also preserves model checks, '
            'malformed-input recovery, ReadStream and single-worker fallback.</p>'
            f'<p>Voron still spends {voron["read_s"]:.2f} s reading and {voron["transfer_s"]:.2f} s '
            'transferring, against a 9.84 s total budget for 10×. Halving transfer would leave about '
            f'{9.84-voron["transfer_s"]/2:.1f} s for reading. Record conversion, model loading and '
            'work-session setup remain serial. EixoY needs faster healing inside one dominant solid. '
            'Its profile puts 40% of sampled CPU time in pcurve approximation, including 32% in '
            'projection grid construction.</p>')

def post_parser_summary():
    chosen = state.get('grid_matched_prefix', 'final76')
    rows = []
    for name, original, target in [('eixoy', 14.16, 1.416), ('voron', 98.41, 9.841)]:
        old = math.sqrt(load_time(chosen + '-control-1', name) * load_time(chosen + '-control-2', name))
        new = math.sqrt(load_time(chosen + '-1', name) * load_time(chosen + '-2', name))
        rows.append(f'<tr><td>{name}</td><td>{old:.2f}</td><td>{new:.2f}</td>'
                    f'<td>{original/new:.2f}×</td><td>{target:.2f}</td></tr>')
    return ('<h2>Parallel projection grid</h2><p>One import on twelve physical cores, '
            'ABBA with and without parallel grid rows. Only native B-splines without custom '
            'evaluators are eligible. Each worker uses a private adaptor; the solver sees the '
            'same seeds in the same order. The speedup column uses the separate original one-core '
            'measurements.</p><table><tr><th>Model</th><th>Serial grid (s)</th>'
            '<th>Parallel grid (s)</th><th>vs. original</th><th>10× target (s)</th></tr>'
            + ''.join(rows) + '</table>'
            '<p>Voron graph evaluation fell from about 0.99 to 0.70 s. Model loading still takes '
            '1.65 s, semantic validation 1.05 s, reference resolution 0.23 s and entity recognition '
            'about 0.40 s. Loading points and directions accounted for 0.66 s in an instrumented run, '
            'including timer overhead. Of 1.07 s inside individual semantic checks, 0.88 s '
            'was in 268,575 edge-curve checks. An isolated replay of those checks with private '
            'dispatch took 0.88 s with one worker, 0.35 s with six, and 0.43 s with twelve '
            '(medians). In a separate preload ABBA, including collection and serial diagnostic '
            'replay, verification fell from 1.10 to 0.64 s and read from 6.19 to 5.63 s. Geometry '
            'and XCAF labels matched. The retained reader instead avoids building forward '
            'lists for native edge, oriented-edge and edge-loop existence tests. This serial '
            'change cut Voron read from 5.91 to 5.47 s without skipping validation. Custom '
            'modules still enumerate shares, and replacement entities still control dispatch.</p>'
            '<p>In EixoY, the slowest shell spent 4.31 s fixing faces, with 2.99 s in one face and '
            '0.77 s in the next. Whole-face parallelism cannot cut the dominant face. Before '
            'parallelizing rows, an instrumented import spent 2.67 s building the grid, of '
            '4.14 s inside the extrema solver. A grid census found strict common corners in 89.2% '
            'of cells, but storing the '
            'certificates slowed the import. An exact 8×8 tile oracle exposed only 25.3% of cells '
            'after excluding tile boundaries, before computing any bounds.</p>'
            '<p>A child-first graph walk predicted all 1,560 Voron solid demands in 4.2 ms. '
            'Overlap with a 192-job window slowed transfer from 12.02 to 12.31 s. Without the '
            'window, the final ABBA run reduced transfer from 12.09 to 9.61 s and total load '
            'from 18.10 to 15.67 s. Workers prepare private binders; the caller still publishes '
            'them in traversal order.</p>'
            '<p>Keeping contiguous rows for minimum-seed selection reduced EixoY transfer '
            'from 4.86 to 4.59 s. In a separate ABBA run, solving native spline seeds in '
            'parallel reduced EixoY transfer from 4.50 to 3.66 s. Results are deduplicated '
            'in seed order. Parallel node distances and ordered candidate discovery each '
            'saved about 0.15 s of EixoY transfer in separate paired runs.</p>'
            '<p>A later census found 743 exact repeated queries among 3,882 EixoY extrema '
            'calls. Only 32 were inside one edge projection; 726 repeated within eight calls. '
            'A bounded cache reuses the ordered extrema only for native spline minimum searches '
            'on the same surface revision and adaptor range. EixoY transfer fell from 3.40 to '
            '3.16 s in confirmation. Voron was flat in screening and faster in confirmation.</p>'
            '<p>EixoY shadowed the global spline search with Newton from the previous UV on '
            'the same nonperiodic surface. Of 2,407 trials, 76 interior solutions met the point '
            'tolerance and matched the selected UV within 1e-8. These queries accounted for only '
            '18 ms of 2.71 s in the global solver, before any interval-wide certification. '
            'The import still uses the global result.</p>'
            '<p>In Voron, 624 of 245,585 exact stored-pcurve checks repeated the same curve '
            'and surface addresses, ranges and transforms on the same thread. They accounted '
            'for 0.48 of 19.77 summed worker-seconds. In 51 cases even the deviation changed, '
            'so address identity is not a valid cache key for stored-pcurve validation.</p>')

def retained_summary():
    chosen = state.get('final_matched_prefix', 'final76')
    rows = []
    for name in ('eixoy', 'voron'):
        original = math.sqrt(load_time('final-geometry-base-1', name)
                             * load_time('final-geometry-base-2', name))
        runs = [timing(f'{chosen}-{i}', name) for i in (1, 2)]
        read, transfer, total = [math.sqrt(math.prod(float(r[k]) for r in runs))
                                 for k in ('read_s', 'transfer_s', 'primary_metric')]
        rss = max(int(r['peak_rss_kib']) for r in runs) / 1048576
        rows.append(f'<tr><td>{name}</td><td>{original:.2f}</td><td>{read:.2f}</td>'
                    f'<td>{transfer:.2f}</td><td>{total:.2f}</td><td>{original/total:.2f}×</td>'
                    f'<td>{rss:.2f}</td><td>{original/10 - read:.2f}</td></tr>')
    return ('<h2>Retained stack</h2><p>Single imports on twelve physical cores. Each time is a '
            'geometric mean of two runs; RSS is the higher peak. The original imports ran '
            'separately on one physical core, so the speedups include parallelism.</p>'
            '<table><tr><th>Input</th><th>Original total (s)</th><th>Read (s)</th>'
            '<th>Transfer (s)</th><th>Total (s)</th><th>Speedup</th><th>Peak RSS (GiB)</th>'
            '<th>10× transfer budget (s)</th></tr>' + ''.join(rows) + '</table>'
            '<p>At current read times, 10× would require cutting EixoY transfer by 68% and '
            'Voron transfer by 54%. EixoY needs less work inside its dominant face, not just '
            'more concurrent faces. Voron needs faster geometry transfer and healing as well '
            'as reader improvements: eliminating the entire read would still leave 9.51 s '
            'to transfer, only 0.33 s under its total target. Neither deleting checks nor '
            'using an uncertified local projection preserved the required import behavior.</p>')

body = [f'<h1>{E(state["title"])}</h1><p>{E(state["summary"])}</p>',
        f'<p>{E(state["machine"])} · {E(state["branch"])} · {E(state["date"])}</p>',
        retained_summary(),
        '<p>Only STEP read and XCAF transfer are timed. Geometry and topology fingerprints '
        'match after normalizing tolerances; measured tolerance differences are at most '
        '1.74e-12 model units. XCAF fingerprints match exactly, including hierarchy, references, '
        'placements, names, visibility and colors. Reader and transfer diagnostics match.</p>',
        '<h2>Why face lookup can scale poorly</h2>'
        '<p>In the FreeCAD PR #25139 path, <code>FindShape</code> can find a named face in '
        'the naming index but reject its label as non-top-level and scan the top-level labels. '
        '<code>FindMainShape</code> then walks labels to find the owner even when each part has '
        'a subshape map. Repeated face lookups can approach O(faces × top-level labels). '
        'In a warm synthetic assembly of 4,000 boxes, looking up a face in the last part took '
        'about 1,043 µs with <code>Search</code> and 0.19 µs with <code>SearchUsingMap</code>. '
        'The map is not a drop-in replacement for shared or located occurrences.</p>'
        '<p>On EixoY, resolving labels ahead of the color queries cut that lookup pass from '
        '135.6 ms to 0.322 ms with identical colors; this excludes the cost of finding labels. '
        'Standalone OCCT spent 0.658 s reading and 13.466 s transferring. Headless FreeCAD '
        '27.1.0 dev with OCCT 8.0.1 imported in 8.71 s, with 13,501 main-thread '
        '<code>Search</code> calls totaling 0.117 s. The PR author reported 0:22 → 0:22 '
        'on EixoY and 6:40 → 3:16 on Voron. These are separate measurements, not an '
        'end-to-end reproduction of the PR timings.</p>',
        '<h2>Replay</h2><p>Apply <code>patches/*.patch</code> in order to '
        f'<code>{E(state["baseline_commit"])}</code>. The resulting tree matches '
        f'<code>{E(state["best_commit"])}</code>. Rebuild OCCT and any dependent binaries: '
        'the series changes an extrema object layout and the general-module vtable. '
        'The compilers and flags were GCC 16.2, C++17, Release, with ccache and without TBB. '
        'To replay the end-to-end comparison, configure both checkouts in <code>build/</code>, '
        'then pass their roots and both STEP inputs to <code>report/measurements/replay.sh</code>. '
        'The original was pinned to CPU 6; final confirmation alternated control, variant, variant, '
        'control on CPUs 0–11, with fresh processes and no SMT siblings. Raw ABBA logs are in '
        '<code>report/measurements/</code>.</p>'
        '<pre>bash report/measurements/replay.sh ORIGINAL_ROOT PATCHED_ROOT EIXOY_STEP VORON_STEP OUTPUT_DIR</pre>',
        '<table><tr><th>Benchmark input</th><th>SHA-256</th></tr>'
        '<tr><td>EixoY.STEP</td><td><code>ece26aa23000f7a1e744f605b0d5c29046ca37e1d89acb35f865201867e00bc0</code></td></tr>'
        '<tr><td>Voron_2.4r2_Assembly.step</td><td><code>06b372e40217caa1a7d1f516cb74887247f809e41e1e389f740f290e98441b55</code></td></tr></table>',
        '<h2>Serial confirmation</h2><p>Experiment 32 was compared with experiment 22 '
        'in an ABBA sequence on one physical core. The original baseline is from a separate batch.</p>',
        '<table><tr><th>Input</th><th>Original (s)</th><th>Experiment 22 (s)</th>'
        '<th>Experiment 32 (s)</th><th>ABBA change</th></tr>',
        *rows_for_matched_runs(), '</table>',
        '<p>Replacing the swarm with bracketed Brent delivered the largest Voron gain. '
        'In the experiment 22 A/B run, eight pinned imports ran together on physical cores, with '
        'variants balanced across L3 caches. Removing the second refinement cut Voron '
        'from 80.00 to 76.06 s and EixoY from 13.08 to 12.84 s. Batches interrupted '
        'by an unrelated build were excluded.</p>',
        '<p>Experiments 23–27 used the eight-core A/B wave. Analytical cylinder checks, '
        'ASCII decoding, diagnostic reuse, projection-grid caching, and direct STEP ID lookup '
        'did not improve total load time enough to keep.</p>',
        '<p>Stage timers on experiment 22 put Voron at 4.88 s scanning and parsing, '
        '0.85 s converting records, 0.69 s preparing entities, 1.77 s loading them, '
        '2.18 s setting up the work session, and 62.08 s transferring roots. '
        'The sharing-graph and scanner experiments (28–29) each saved about 4% of read time, '
        'but neither justified keeping the change.</p>',
        '<p>The Voron CPU profile attributed 36% of sampled work to exact curve-on-surface checks. '
        'Starting every Brent bracket at its best sample failed a rational-surface parameter test. '
        'Starting only the endpoint brackets there passed all 83 focused tests.</p>',
        '<p>Per-solid timers separated geometric conversion from healing. On EixoY, one of 74 '
        'solids consumed 6.57 of 8.42 s of healing; conversion took 0.07 s. On Voron, 1,563 '
        'solids took 52.65 s to heal and 1.63 s to convert. The ten most expensive accounted '
        'for 13.81 s, so independent solids offer more parallel work on Voron than EixoY. '
        'The retained solid-transfer path gives each job private actor state and bindings, '
        'then publishes those bindings in the original traversal order. Conflicting bindings '
        'and non-manifold imports use the serial path.</p>',
        '<h2>Parallel validation</h2><p>One import at a time, allowed six physical cores. '
        'Experiment 35 used ABBA against experiment 32; experiment 36 repeated the candidate '
        'with stricter type checks. Each worker owns its adaptor caches.</p>',
        '<table><tr><th>Input</th><th>Experiment 32 (s)</th><th>Experiment 35 (s)</th>'
        '<th>ABBA change</th><th>Experiment 36 (s)</th></tr>',
        *rows_for_parallel_runs(), '</table>',
        '<h2>Parallel manifold solid transfer</h2><p>One import at a time. On six physical '
        'cores, experiment 42 reduced EixoY from 8.97 to 7.27 s and Voron from 56.47 to 24.20 s '
        'against experiment 36. On twelve physical cores, experiment 43 reached 7.30 s and '
        '21.90 s. The ABBA run with rolling projection rows reached 7.21 and 21.36 s, '
        'versus 7.43 and 21.45 s for matched controls.</p>',
        reader_summary(),
        '<h2>Flex and Bison tuning</h2><p>Both changes are in the retained stack. '
        'Full Flex tables avoid storing each byte’s scanner state; Bison now reduces arguments '
        'directly into lists. The merged code reduced single-core read time from 0.66 to 0.59 s '
        'on EixoY and from 10.64 to 9.61 s on Voron. On twelve cores, Voron import fell from '
        '17.94 to 17.59 s; EixoY rose from 6.93 to 7.06 s.</p>',
        '<p>An AVX2 prototype accelerated only the pre-scan that finds safe slice boundaries. '
        'Voron’s median fell from 257 to 92 ms; slice offsets matched on both files. '
        'That saves about 0.17 s, or under 1% of the import even if fully realized. '
        'No SIMD code is in the stack.</p>',
        '<h2>re2c lexer</h2><p>Both variants kept the Bison grammar and the parser’s record format. '
        'The faster variant read token text directly from input slices. Against full-table '
        'Flex on one core, syntax parsing improved from 0.241 to 0.210 s on EixoY and '
        '3.82 to 3.57 s on Voron. With twelve workers, full STEP read rose from 0.453 to '
        '0.487 s and 6.15 to 6.24 s, respectively. Ordered records, diagnostics, geometry, '
        'and XCAF matched. The stack keeps Flex.</p>',
        '<p>Disabling all healing gave 0.82 s on EixoY and 13.31 s on Voron but changed topology '
        'on both. Skipping only the final same-parameter sweep reduced required tolerances '
        'by up to 0.0583 model units.</p>',
        post_parser_summary(),
        f'<p>Focused tests: {E(state.get("focused_test_summary", "958 passed and 2 skipped"))}. '
        'The focused checks covered STEP/XCAF, '
        'extrema, spline evaluation, curve validation and healing. A separate test exercised '
        'cancellation during solid transfer and fallback with a single-worker pool. '
        'Earlier DRAW healing grids: 37 passed, 3 known problems, 28 missing-data skips.</p>',
        '<table><tr><th>Experiment</th><th>EixoY (s)</th><th>Voron (s)</th>'
        '<th>Geomean (s)</th><th>vs. baseline</th><th>Verdict</th></tr>']
for m in exps:
    val = m.get('per_input', {})
    metric = m.get('metric') or None
    change = '—' if metric is None else f'{(metric/base-1)*100:+.1f}%'
    if m['exp'] >= 23:
        change = '—'
    body.append(f'<tr><td>{m["exp"]}. {E(m["title"])}</td><td>{cell(val.get("eixoy"))}</td>'
                f'<td>{cell(val.get("voron"))}</td><td>{cell(metric)}</td>'
                f'<td>{change}</td><td>{E(m.get("status", "pending"))}</td></tr>')
body.append('</table><h2>Accepted patches</h2><ol>')
for m in exps:
    if 'patch' in m:
        body.append(f'<li><code>{E(m["patch"])}</code></li>')
body.append('</ol><h2>Matched ABBA confirmation</h2><p>Unrolling common pole dimensions '
            'was 0.27% slower overall. This table covers only the original unrolling experiment.</p>'
            '<table><tr><th>Input</th><th>Baseline (s)</th><th>Unrolled (s)</th></tr>')
confirmation = exps[1]['confirmation']['per_input']
for name in ('eixoy', 'voron'):
    body.append(f'<tr><td>{name}</td><td>{confirmation["base"][name]:.2f}</td>'
                f'<td>{confirmation["best"][name]:.2f}</td></tr>')
body.append('</table><h2>Initial profile</h2><p>EixoY spent most of its CPU time in spline '
            'evaluation and surface projection. Voron spent time across geometry validation, '
            'healing, and parsing.</p>')
for m in exps:
    body.append(f'<section><h1>{m["exp"]}. {E(m["title"])}</h1><p>Commit: <code>{E(m["commit"])}</code></p>')
    for key in ('hypothesis', 'prediction', 'verdict', 'reflection'):
        if key in m:
            body.append(f'<p><strong>{key.capitalize()}:</strong> {E(m[key])}</p>')
    body.append('<table><tr><th>Run</th><th>Read (s)</th><th>Transfer (s)</th></tr>')
    for x in m.get('measurements', []):
        body.append(f'<tr><td>{E(x["input"])}</td><td>{x["read"]:.3f}</td><td>{x["transfer"]:.3f}</td></tr>')
    body.append('</table>')
    if 'paired' in m:
        body.append('<table><tr><th>Input</th><th>Control load (s)</th><th>Candidate load (s)</th>'
                    '<th>Control read (s)</th><th>Candidate read (s)</th></tr>')
        for model in ('eixoy', 'voron'):
            control, variant = (m['paired'][key][model] for key in ('control', 'variant'))
            body.append(f'<tr><td>{model}</td><td>{control["primary_metric"]:.2f}</td>'
                        f'<td>{variant["primary_metric"]:.2f}</td><td>{control["read_s"]:.2f}</td>'
                        f'<td>{variant["read_s"]:.2f}</td></tr>')
        body.append('</table>')
    if m.get('resource'):
        body.append(f'<p>Peak RSS: {m["resource"]:.2f} GiB.</p>')
    diff = report / 'experiments' / f'{m["exp"]:03d}' / 'change.patch'
    if diff.stat().st_size:
        body.append(f'<h2>Change</h2><pre>{E(diff.read_text().partition("diff --git ")[2])}</pre>')
    body.append('</section>')

(report / 'report.html').write_text('''<!doctype html><meta charset="utf-8"><title>OCCT STEP loading</title>
<style>@page{size:A4;margin:12mm}body{font:11pt system-ui;margin:0;line-height:1.26}
h1{font-size:18pt}h2{font-size:13pt}p{margin:6pt 0}table{border-collapse:collapse;width:100%}
th,td{text-align:left;padding:3pt 5pt;border-bottom:1px solid #b3b3b3}
section{break-before:page}pre{font-size:6.3pt;line-height:1.04;white-space:pre-wrap;overflow-wrap:anywhere}
</style>''' + '\n'.join(body))
