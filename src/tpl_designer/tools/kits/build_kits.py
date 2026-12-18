# -*- coding: utf-8 -*-
"""Сборка комплектов заданий (*.tkit) для библиотеки TPL Designer.

usage: python build_kits.py <папка исходных заданий> <папка расчётов> <куда> [id ...]

Исходные задания: <папка>/<src>/<src>/{tasks,scripts}; расчёты (для картинок, файлов .eps и времени):
<папка расчётов>/<src>/tasks и <папка расчётов>/../tools/runs.csv.

Файл .tkit: "TMCKIT1\n", uint32 LE — длина манифеста, манифест (JSON), затем блоки. Манифест и блоки
сжаты как в qCompress: uint32 BE — длина, поток zlib. Блок вида "eps" — файлы распределения ε:
шапка и значения float32, записанные разностями по строкам с перестановкой байтов; номера узлов
(0, 1, 2, …) не хранятся.
"""
import io
import json
import pathlib
import re
import struct
import sys
import zlib

import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import kits_data                                                            # noqa: E402

SRC, RUN, OUT = (pathlib.Path(q).resolve() for q in sys.argv[1:4])
ONLY = sys.argv[4:]
LATE = json.loads((RUN.parent / 'tools' / 'late.json').read_text(encoding='utf-8')) if (RUN.parent / 'tools' / 'late.json').exists() else {}


def qz(b):
    return struct.pack('>I', len(b)) + zlib.compress(b, 9)


def eps_block(raw):
    he = raw.index(b'\n', raw.index(b'#sValueFormat')) + 1
    nx, ny = (int(re.search(rb'#n%s (\d+)' % k, raw[:he])[1]) for k in (b'X', b'Y'))
    rec = np.frombuffer(raw, dtype=[('v', '<u4'), ('n', '<u4')], offset=he)
    assert len(rec) == nx * ny and (rec['n'] == np.arange(nx * ny)).all(), 'неожиданный порядок узлов .eps'
    v = rec['v'].reshape(ny, nx)
    d = v.copy()
    d[1:] -= v[:-1]
    body = np.frombuffer(d.tobytes(), np.uint8).reshape(-1, 4).T.tobytes()
    return struct.pack('<II', he, nx) + raw[:he] + body


def eps_back(b):
    he, nx = struct.unpack_from('<II', b)
    body = np.frombuffer(b, np.uint8, offset=8 + he).reshape(4, -1).T.copy().view('<u4').reshape(-1, nx)
    v = np.cumsum(body, axis=0, dtype=np.uint32)
    rec = np.empty(v.size, dtype=[('v', '<u4'), ('n', '<u4')])
    rec['v'], rec['n'] = v.ravel(), np.arange(v.size)
    return b[8:8 + he] + rec.tobytes()


# ------------------------------------------------------------------ картинки
BG, FG, DIM, ACC = '#0a0e16', '#e7eef7', '#9fb0c8', '#34e3c4'
plt.rcParams.update({'figure.facecolor': BG, 'axes.facecolor': '#131a28', 'axes.edgecolor': '#243049', 'axes.labelcolor': DIM, 'xtick.color': DIM,
                     'ytick.color': DIM, 'text.color': FG, 'grid.color': '#243049', 'legend.facecolor': '#131a28', 'legend.edgecolor': '#243049',
                     'font.family': 'Segoe UI', 'font.size': 10, 'savefig.facecolor': BG,
                     'axes.prop_cycle': matplotlib.cycler(color=[ACC, '#ffb454', '#b07cff', '#ff6b6b', '#5ea8ff'])})


def png(im):
    b = io.BytesIO()
    im.convert('RGB').quantize(128, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(b, 'PNG', optimize=True)
    return b.getvalue()


def fig_png(fig):
    b = io.BytesIO()
    fig.savefig(b, dpi=100, bbox_inches='tight', pad_inches=0.12)
    plt.close(fig)
    return png(Image.open(io.BytesIO(b.getvalue())))


def field(path):
    """Поле .AMP: (nx, ny, массив)."""
    raw = pathlib.Path(path).read_bytes()
    g = lambda t: int(re.search(rb'#TMCGROFLD_%s (\d+)' % t, raw)[1])       # noqa: E731
    nx, ny = g(b'nX'), g(b'nY')
    off = raw.index(b'\n', raw.rindex(b'#TMCGROFLD_nY')) + 1
    full = np.frombuffer(raw[off:off + ny * (nx * 8 + 2) - 2] + b'\r\n', np.uint8).reshape(ny, nx * 8 + 2)
    return full[:, :nx * 8].copy().view('<f8').reshape(ny, nx)


def cover_field(path, db=None):
    a = np.abs(field(path))
    a = np.maximum(a, 0)
    hi = np.percentile(a[a > 0], 99.7)
    z = np.clip(a / hi, 0, 1) if db is None else np.clip(1 + 20 * np.log10(np.maximum(a / hi, 1e-9)) / db, 0, 1)
    rgb = (plt.get_cmap('magma')(z)[::-1, :, :3] * 255).astype(np.uint8)
    return fit(Image.fromarray(rgb))


def fit(im, w=600, h=360):
    """Картинка целиком в рамке w × h на фоне программы."""
    k = min(w / im.width, h / im.height)
    im = im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.Resampling.LANCZOS)
    out = Image.new('RGB', (w, h), BG)
    out.paste(im, ((w - im.width) // 2, (h - im.height) // 2))
    return out


def tmc(kit):
    sys.path[:] = [p for p in sys.path if 'scripts' not in p]
    sys.path.insert(0, str(SRC / kit['src'] / kit['src'] / 'scripts'))
    for m in ('tmc_io', 'gpr_model', 'radargram', 'make_tasks', 'plume_model'):
        sys.modules.pop(m, None)
    import tmc_io
    return tmc_io


def sweep(io_, files):
    r = []
    for p in files:
        for f, S in io_.read_s_matrix(p):
            j = [k for k in range(S.shape[1]) if not np.isnan(S[:, k]).all()][0]
            r.append((f / 1e9, S[:, j]))
    r.sort(key=lambda q: q[0])
    return np.array([q[0] for q in r]), np.array([q[1] for q in r])


db = lambda v: 20 * np.log10(np.maximum(np.abs(v), 1e-6))                  # noqa: E731


def plots(kit, en):
    """График главного результата комплекта; None — достаточно карты поля."""
    T = RUN / kit['src'] / 'tasks'
    t = lambda ru, e: e if en else ru                                       # noqa: E731
    q = kit['id']
    io_ = tmc(kit)
    fig, ax = plt.subplots(figsize=(6.4, 3.5))
    ax.grid(alpha=.6)
    ghz = t('частота, ГГц', 'frequency, GHz')
    if q == 'intro':
        f, S = sweep(io_, [T / 'waveguide/wg.s'])
        ax.plot(f, abs(S[:, 0]), 'o-', ms=3, label='|S11|'); ax.plot(f, abs(S[:, 1]), 'o-', ms=3, label='|S21|')
        ax.set_xlabel(ghz); ax.set_title(t('Волновод с вставкой ε = 2', 'Waveguide with an ε = 2 insert'))
    elif q == 'wg_h':
        for l in (15, 20):
            f, S = sweep(io_, [p for k in ('st', 'fine') for p in (T / 'stub').glob('%s%d_*.s' % (k, l))])
            ax.plot(f, abs(S[:, 1]), label=t('шлейф %d мм', '%d mm stub') % l)
        ax.set_xlabel(ghz); ax.set_ylabel('|S21|'); ax.set_title(t('Шлейфы в Н-плоскости', 'H-plane stubs'))
    elif q == 'wg_e':
        f, S = sweep(io_, [T / 'practicum/08_bridge_3dB.s'])
        for k in range(4):
            ax.plot(f, abs(S[:, k]), label='|S%d1|' % (k + 1))
        ax.set_xlabel(ghz); ax.set_title(t('Мост 3 дБ в Е-плоскости', 'E-plane 3 dB coupler'))
    elif q == 'bridge':
        G = [sweep(io_, [T / d / 'quarter.s']) for d in ('qpp_XX_XX', 'qpm_XX_KZ', 'qmp_KZ_XX', 'qmm_KZ_KZ')]
        f = G[0][0]; pp, pm, mp, mm = (g[1][:, 0] for g in G)
        for n, v in (('S11', pp + pm + mp + mm), ('S21', pp + pm - mp - mm), ('S31', pp - pm + mp - mm), ('S41', pp - pm - mp + mm)):
            ax.plot(f, abs(v) / 4, label='|%s|' % n)
        ax.set_xlabel(ghz); ax.set_title(t('Мост из четырёх расчётов четверти', 'Coupler from four quarter runs'))
    elif q == 'lec01':
        for m, n in (('h', t('Н-модель', 'H model')), ('e', t('Е-модель', 'E model'))):
            f, S = sweep(io_, (T / 'L04').glob(m + '_*.s'))
            b = np.sqrt((2 * np.pi * f / 299.792458) ** 2 - (np.pi / 23) ** 2) * 60
            ax.plot(f, np.degrees(np.angle(np.exp(1j * (-np.angle(S[:, 1]) - b)))), 'o-', ms=3, label=n)
        ax.set_xlabel(ghz); ax.set_ylabel(t('фаза S21 минус теория, °', 'phase of S21 minus theory, °')); ax.set_title(t('Волновод 60 мм: точность фазы', '60 mm waveguide: phase accuracy'))
    elif q == 'lec04':
        for k, n in (('u', t('без диафрагмы', 'without the iris')), ('m', t('с диафрагмой', 'with the iris'))):
            f, S = sweep(io_, (T / 'match').glob(k + '_*.s')); g = abs(S[:, 0])
            ax.plot(f, (1 + g) / (1 - g), 'o-', ms=3, label=n)
        ax.axhline(1.5, ls=':', color=DIM); ax.set_xlabel(ghz); ax.set_ylabel(t('КСВ', 'VSWR')); ax.set_title(t('Согласование диафрагмой', 'Matching with an iris'))
    elif q == 'lec06':
        f, S = sweep(io_, [T / 'filter20/filter3.s'])
        ax.plot(f, db(S[:, 0]), 'o-', ms=3, label='|S11|'); ax.plot(f, db(S[:, 1]), 'o-', ms=3, label='|S21|')
        ax.set_xlabel(ghz); ax.set_ylabel(t('дБ', 'dB')); ax.set_title(t('Фильтр: 25 частот', 'Filter: 25 frequencies'))
    elif q == 'horn':
        f, S = sweep(io_, [T / 'sweep/horn.s'])
        D = sorted((io_.read_dat(p)[0] / 1e9, 10 * np.log10(io_.pattern(*io_.read_dat(p))[2])) for p in (T / 'sweep').glob('horn_f*.DAT'))
        ax.plot(*zip(*D), 'o-', ms=3, label=t('КНД (2D), дБ', 'directivity (2D), dB'))
        ax2 = ax.twinx(); ax2.plot(f, db(S[:, 0]), color='#ffb454'); ax2.set_ylabel(t('|S11|, дБ (оранжевая)', '|S11|, dB (orange)'))
        ax.set_xlabel(ghz); ax.set_title(t('Рупор: КНД и согласование', 'Horn: directivity and matching'))
    elif q == 'tokamak':
        tt, P = io_.read_t(next((T / 'bump').glob('*.t')))
        for k in sorted(P):
            ax.plot(tt, P[k][1], lw=.5, label=t('вход %d', 'port %d') % k)
        ax.set_xlabel(t('время, нс', 'time, ns')); ax.set_title(t('Отражённые сигналы на рупорах', 'Reflected signals at the horns'))
    elif q == 'lalezari':
        for m in (600, 1000, 1500):
            a = np.loadtxt(T / ('pattern_%dMHz' % m) / 'pattern.txt')
            ax.plot(a[:, 0], np.maximum(a[:, 1], -35), label=t('%g ГГц', '%g GHz') % (m / 1000))
        ax.set_xlabel(t('угол от оси, °', 'angle from the axis, °')); ax.set_ylabel(t('дБ', 'dB')); ax.set_title(t('Диаграмма направленности', 'Radiation pattern'))
    elif q == 'chamber':
        C = T / 'cells'
        uo = lambda n: (lambda r: (r[0], r[1][sorted(r[1])[-1]][1]))(io_.read_t(C / (n + '.t')))  # noqa: E731
        tt, m = uo('metal_b100'); e = uo('empty_b100')[1]; n = 1 << 16; f = np.fft.rfftfreq(n, tt[1] - tt[0]); s = (f > .25) & (f < 5); Gm = np.fft.rfft(m - e, n)
        for h in (75, 150, 300, 600):
            g = db(np.fft.rfft(uo('p%d_s010' % h)[1] - e, n)[s] / Gm[s])
            ax.plot(f[s][4:-4], np.convolve(g, np.ones(9) / 9, 'valid'), label=t('%d мм', '%d mm') % h)
        ax.set_xlabel(ghz); ax.set_ylabel(t('|Γ|, дБ', '|Γ|, dB')); ax.set_title(t('Отражение от пирамид разной высоты', 'Reflection from pyramids of different height'))
    elif q == 'gpr':
        import radargram as R
        tt, x, r = R.collect(T / 'bscan_H_dry'); tt, r = R.resample(tt, r); M = R.gain(tt, R.bgremove(R.dewow(tt, r))); s = tt <= 25
        v = np.percentile(abs(M[:, s & (tt > 3)]), 99.3)
        ax.grid(False); ax.imshow(M[:, s].T, aspect='auto', cmap='gray', vmin=-v, vmax=v, extent=[x[0] / 1000, x[-1] / 1000, 25, 0])
        ax.set_xlabel(t('положение антенны, м', 'antenna position, m')); ax.set_ylabel(t('время, нс', 'time, ns')); ax.set_title(t('Радарограмма, сухой грунт', 'Radargram, dry soil'))
        return fig
    elif q == 'rcs':
        for k, n in (('plane', t('самолёт', 'aircraft')), ('wing33', t('крыло 33°', '33° wing')), ('wing33abs', t('то же с поглотителем', 'same with the absorber'))):
            a = np.loadtxt(T / (k + '_rcs.txt')); ax.plot(a[:, 0], a[:, 1], lw=1, label=n)
        ax.set_xlabel(t('ракурс, ° (0 — в нос)', 'aspect angle, ° (0 is nose-on)')); ax.set_ylabel(t('ЭПР, дБ·м', 'RCS, dB·m')); ax.set_title(t('ЭПР по ракурсу, 0,4–1,2 ГГц', 'RCS versus angle, 0.4–1.2 GHz'))
    elif q == 'plume':
        import make_tasks as mt
        import plume_model as pm
        from scipy.ndimage import map_coordinates
        th = np.arange(0.0, 180.01, 0.1)
        for f in (0.4, 4.0, 10.0):
            P, tg = {}, mt.tag(f)
            R = mt.TASKS[f]['rc']
            for kind in ('bare', 'plume'):
                m, A = io_.read_field(T / f'{kind}_{tg}' / f'{kind}_{tg}.AMP')
                x, y = io_.axes(m)
                x = x + mt.TASKS[f]['xl']
                xs, ys = pm.X_ANT - R * np.cos(np.radians(th)), pm.R_BODY + R * np.sin(np.radians(th))
                v = map_coordinates(A, [(ys - y[0]) / (y[1] - y[0]), (xs - x[0]) / (x[1] - x[0])], order=1, mode='nearest') ** 2
                k = max(1, int(round(np.degrees(0.299792458 / f / R) / 0.1)))
                P[kind] = np.convolve(v, np.ones(k) / k, mode='same')
            s = th > 90
            ax.plot(th[s], 10 * np.log10(np.maximum(P['plume'], 1e-30) / np.maximum(P['bare'], 1e-30))[s], label=t('%g ГГц', '%g GHz') % f)
        ax.set_ylim(-45, 12); ax.set_xlabel(t('угол от направления полёта, °', 'angle from the flight direction, °')); ax.set_ylabel(t('дБ', 'dB'))
        ax.set_title(t('Изменение сигнала из-за факела', 'Signal change caused by the plume'))
    elif q == 'hyper':
        tg = '4'
        a0 = io_.read_field(T / ('inc_' + tg) / ('hyper_inc_%s.AMP' % tg))[1]
        ref = np.median(a0[a0 > 0])
        for v, n in (('bare', t('без оболочки', 'no sheath')), ('sheath', t('с оболочкой', 'with the sheath'))):
            m, A = io_.read_field(T / f'{v}_{tg}' / f'hyper_{v}_{tg}.AMP')
            x, y = io_.axes(m)
            j = int(np.argmin(abs(y - y.mean())))
            ax.plot(x, np.maximum(db(A[j] / ref), -125), label=n, lw=1)
        ax.set_ylim(-125, 15); ax.set_xlabel(t('x вдоль оси, м', 'x along the axis, m')); ax.set_ylabel(t('|H|, дБ к падающей волне', '|H|, dB re incident wave'))
        ax.set_title(t('Поле на оси аппарата, 4 ГГц', 'Field on the vehicle axis, 4 GHz'))
    else:
        plt.close(fig)
        return None
    ax.legend(fontsize=8)
    return fig


def cover(kit):
    c = kit['cover']
    if c == '@gpr':
        f = plots(kit, True); f.axes[0].set_title(''); f.axes[0].axis('off')
        return fit(Image.open(io.BytesIO(fig_png(f))).convert('RGB'))
    if c == '@rcs':
        T = RUN / kit['src'] / 'tasks'
        f = plt.figure(figsize=(4, 4)); ax = f.add_subplot(projection='polar')
        for k in ('plane', 'wing33abs'):
            a = np.loadtxt(T / (k + '_rcs.txt')); s = np.maximum(a[:, 1], -25)
            ax.plot(np.radians(np.r_[-a[::-1, 0], a[:, 0]]), np.r_[s[::-1], s], lw=1.2)
        ax.set_theta_zero_location('N'); ax.set_xticklabels([]); ax.set_yticklabels([])
        return fit(Image.open(io.BytesIO(fig_png(f))).convert('RGB'))
    if c == '@chamber':
        # Отдельный короткий расчёт камеры (9,5 нс): волна рупора подходит к пирамидам.
        d = RUN.parent / 'runs_cover' / 'ch'
        F = field(d / 'pyr300.ex')
        x1, y1 = F.shape[1] * 2.5e-3, F.shape[0] * 2.5e-3
        f, ax = plt.subplots(figsize=(6, 3.6), facecolor=BG)
        v = np.percentile(abs(F), 99.3)
        ax.imshow(np.sign(F) * np.sqrt(abs(F) / v), origin='lower', extent=(0, x1, 0, y1), cmap=matplotlib.colors.LinearSegmentedColormap.from_list('d', ['#8fd0ff', '#2f7de0', BG, '#ff7a3c', '#ffe08a']), vmin=-1, vmax=1)
        raw = (d / 'pyr300.tt').read_bytes()
        txt = raw[:raw.index(b'#BlockListEnd')].decode('latin1') if b'#BlockListEnd' in raw else raw[:400000].decode('latin1')
        for m in re.finditer(r'POLYGON_STAT ?\n[^\n]*\n\s*(?:\d+ )+(\d+)\n((?:-?[\d.e-]+ -?[\d.e-]+\n)+)', txt):
            q = np.array([list(map(float, r.split())) for r in m[2].splitlines()[:int(m[1])]])
            if np.ptp(q[:, 0]) < 1.0:                                         # пирамиды; стены и рупор — линией
                ax.fill(q[:, 0], q[:, 1], fc='#1d2b44', ec=ACC, lw=0.4)
            else:
                ax.plot(*np.vstack([q, q[:1]]).T, color=FG, lw=0.8)
        ax.axis('off'); ax.set_xlim(0, x1); ax.set_ylim(0, y1)
        return fit(Image.open(io.BytesIO(fig_png(f))).convert('RGB'))
    p = RUN / c
    p = next(p.parent.glob('*.AMP')) if p.name == '*' else p.with_suffix('.AMP')
    return cover_field(p, 45 if kit['id'] in ('plume', 'hyper', 'lalezari', 'lec06') else None)


# ------------------------------------------------------------------ упаковка
SERIAL = set()      # задания, время которых измерено последовательным расчётом


def seconds():
    """Измеренное время заданий: путь -> секунды."""
    r = {}
    for l in (RUN.parent / 'tools' / 'runs.csv').read_text(encoding='utf-8').splitlines():
        q = l.split(';')
        if len(q) >= 4 and q[2] == '0':
            r[q[0].split('/runs/')[-1]] = float(q[3])
    # точнее — журналы последовательного расчёта сохранённых комплектов
    for log in (RUN.parent.parent / 'kits_run' / 'kits').glob('*/run_log.csv'):
        for l in log.read_text(encoding='utf-8-sig').splitlines():
            q = l.split(';')
            if q[1] == '0':
                r['%s/%s' % (log.parent.name, q[0])] = float(q[2])
                SERIAL.add('%s/%s' % (log.parent.name, q[0]))
    return r


def s_files(d, tpl, text, single):
    """Файлы .s, которые дописывает задание (по папке расчётов)."""
    have = {p.name for p in d.glob('*.s')}
    if single:
        return sorted(have)
    lit = {n + '.s' for n in re.findall(r'^\s*SMATRIX\s+(\w+);', text, re.M)} | {tpl.stem + '.s'}
    return sorted(have & lit)


def natural(n):
    return [int(q) if q.isdigit() else q.lower() for q in re.split(r'(\d+)', n)]


def build(kit, sec):
    s0, r0 = SRC / kit['src'] / kit['src'], RUN / kit['src']
    files, blocks, data = [], [], []

    def block(raw, kind='raw'):
        z = qz(raw)
        blocks.append(dict(o=sum(map(len, data)), n=len(z), t=kind))
        data.append(z)
        return len(blocks) - 1

    def solid(items):
        b, o = io.BytesIO(), []
        for path, raw in items:
            o.append((path, b.tell(), len(raw))); b.write(raw)
        k = block(b.getvalue())
        files.extend(dict(p=p, b=k, o=q, n=n) for p, q, n in o)

    tasks, groups = [], []
    for name, ru, en in kit['groups']:
        d = s0 / 'tasks' / name
        if not d.exists():
            d = r0 / 'tasks' / name                                       # задание добавлено из материалов ролика
        rd = r0 / 'tasks' / name
        src = sorted((p for p in d.iterdir() if p.is_file() and p.suffix.lower() in ('.tpl', '.h', '.sig', '.eps')), key=lambda p: natural(p.name))
        if name in kit.get('only', {}):
            src = [p for p in src if p.name in kit['only'][name]]
        src += [p for p in rd.glob('*.eps') if p.name not in {q.name for q in src} and not (d / p.name).exists() and kit['id'] == 'plume']
        text = {p.name: p.read_bytes().decode('cp1251', 'replace') for p in src if p.suffix.lower() in ('.tpl', '.h')}
        inc = {m.lower(): m for x in text.values() for m in re.findall(r'^\s*#include\s+"?([^\s";]+)', x, re.M)}
        items, tpl = [], [p for p in src if p.suffix.lower() == '.tpl']
        for p in src:
            path = 'tasks/%s/%s' % (name, inc.get(p.name.lower(), p.name))  # имя — как в #include: в Linux регистр важен
            raw = p.read_bytes()
            if p.suffix.lower() == '.eps':
                b = eps_block(raw)
                assert eps_back(b) == raw, p
                files.append(dict(p=path, b=block(b, 'eps'), o=0, n=len(raw)))
            else:
                items.append((path, raw))
        solid(items)
        tt, one = 0.0, []
        for p in tpl:
            x = text[p.name]
            m = re.search(r'Ядро:\s*(?:PlanarRT\s*([HX])|tmc_rt([hx]))', x)
            k = (m.group(1) or m.group(2)).upper() if m else 'H'
            rel = 'tasks/%s/%s' % (name, p.name)
            key = '%s/%s' % (kit['src'], rel)
            tt += sec.get(key, 0)
            if key in SERIAL:
                one.append(sec[key])
            tasks.append(';'.join([k, rel] + s_files(rd, p, x, len(tpl) == 1)))
        if one and len(one) < len(tpl):                                     # измерена часть одинаковых заданий
            tt = np.mean(one) * len(tpl)
        groups.append(dict(dir=name, ru=ru, en=en, n=len(tpl), sec=round(tt)))
    if kit.get('scripts'):
        sc = []
        for n in ['tmc_io.py'] + kit['scripts']:
            b = (s0 / 'scripts' / n).read_bytes()
            sc.append(('scripts/' + n, b.replace('v2 (16.11, замечание пользователя: «правая стенка рупора дырявая»): '.encode(), b'')))
        solid(sc)
    pics = [dict(b=block(png(cover(kit))))]
    ru, en = plots(kit, False), plots(kit, True)
    if ru is not None:
        pics.append(dict(b=block(fig_png(ru)), en=block(fig_png(en))))

    def late(v):
        for k, x in LATE.items():
            v = v.replace('@%s@' % k, x)
        return v
    def en_num(v):
        v = re.sub(r'(?<=\d),(?=\d)', '.', v)
        for a, b in ((' и ', ' and '), ('дБ', 'dB'), ('·м', '·m'), ('ГГц', 'GHz'), ('нс', 'ns'), ('см', 'cm'), ('мм', 'mm')):
            v = v.replace(a, b)
        assert not re.search('[а-яА-Я]', v), v
        return v
    man = dict(id=kit['id'], folder=kit['src'], kernel=kit['kernel'], title=kit['title'], summary=kit['summary'], view=kit['view'], note=kit.get('note', ['', '']),
               scripts=bool(kit.get('scripts')), groups=[{k: late(v) if isinstance(v, str) else v for k, v in g.items()} for g in groups],
               rows=[[r[0], r[1], late(r[2]), en_num(late(r[2])), late(r[3]), en_num(late(r[3]))] for r in kit['rows']], tasks=tasks, pictures=pics, blocks=blocks, files=files)
    js = json.dumps(man, ensure_ascii=False, separators=(',', ':'))
    left = sorted(set(re.findall(r'@[A-Z_]{3,}@', js)))
    if left:
        print('  ВНИМАНИЕ, не заполнено:', left)
    z = qz(js.encode('utf-8'))
    OUT.mkdir(parents=True, exist_ok=True)
    p = OUT / (kit['id'] + '.tkit')
    p.write_bytes(b'TMCKIT1\n' + struct.pack('<I', len(z)) + z + b''.join(data))
    print('%-9s заданий %4d, файлов %4d, %6.2f МБ, время расчёта %s' % (kit['id'], len(tasks), len(files), p.stat().st_size / 1e6, [(g['dir'], g['n'], g['sec']) for g in groups]), flush=True)


if __name__ == '__main__':
    S = seconds()
    for q in kits_data.KITS:
        if not ONLY or q['id'] in ONLY:
            build(q, S)
    have = [q['id'] for q in kits_data.KITS if (OUT / (q['id'] + '.tkit')).exists()]
    (OUT / 'order.txt').write_bytes(('\n'.join(have) + '\n').encode())
    qrc = (HERE / 'kits.qrc.in').read_text(encoding='utf-8')
    (OUT / 'kits.qrc').write_bytes(qrc.replace('@KITS@', '\n'.join('        <file>%s.tkit</file>' % h for h in have)).encode('utf-8'))
