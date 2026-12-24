#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
bsp_deps.py - зависимости карт GoldSrc (BSP v30) для CS 1.6.

Что делает:
  1. parse   : разбирает .bsp (сущности, внешние текстуры, wad, skyname) -> JSON
  2. check   : сверяет результат с деревом файлов (HL root), парсит WAD3,
               проверяет скайбокс/.res/.txt/overviews/ресурсы сущностей,
               пишет C_map_files.tsv и C_maps.md-таблицы.

Использование (дерево файлов = копия/зеркало папки Half-Life с подпапками cstrike, valve):
  python3 bsp_deps.py parse --hl /path/HLroot --maps map1,map2,... --out parsed.json
  python3 bsp_deps.py check --hl /path/HLroot --parsed parsed.json --tsv out.tsv --json report.json

Для запуска прямо на Windows у игрока (финальная проверка пакета):
  python bsp_deps.py full --hl "C:\\...\\Half-Life" --mapcycle cstrike\\mapcycle.txt
Ничего на диске не изменяет, только читает.
"""
import os, sys, re, json, struct, argparse, glob

LUMP_ENTITIES = 0
LUMP_TEXTURES = 2

# ключи сущностей, значения которых - ресурсы
RES_EXT = ('.wav', '.mp3', '.spr', '.mdl', '.tga', '.bmp', '.wad', '.txt', '.res', '.ogg')
SOUND_KEYS = ('noise', 'noise1', 'noise2', 'noise3', 'movesnd', 'stopsnd', 'message')
SKIP_KEYS = ('wad', 'skyname', 'classname', 'origin', 'targetname', 'target', 'angles')


def read_bsp(path):
    with open(path, 'rb') as f:
        data = f.read()
    ver = struct.unpack_from('<i', data, 0)[0]
    lumps = [struct.unpack_from('<ii', data, 4 + 8 * i) for i in range(15)]
    return data, ver, lumps


def parse_entities(text):
    ents = []
    # формат: { "key" "value" ... }
    for blk in re.finditer(r'\{(.*?)\}', text, re.S):
        kv = re.findall(r'"([^"]*)"\s+"([^"]*)"', blk.group(1))
        if kv:
            ents.append(kv)  # список пар (допускаем повтор ключей)
    return ents


def parse_textures(data, ofs, ln):
    """Возвращает [(name,w,h,embedded)]"""
    out = []
    if ln <= 0:
        return out
    cnt = struct.unpack_from('<i', data, ofs)[0]
    offs = struct.unpack_from('<%di' % cnt, data, ofs + 4)
    for o in offs:
        if o == -1:
            out.append(('<-1>', 0, 0, False))
            continue
        base = ofs + o
        name = data[base:base + 16].split(b'\0')[0].decode('latin-1')
        w, h = struct.unpack_from('<II', data, base + 16)
        mo = struct.unpack_from('<4I', data, base + 24)
        out.append((name, w, h, mo[0] != 0))
    return out


def parse_bsp(path):
    data, ver, lumps = read_bsp(path)
    info = {'file': os.path.basename(path), 'size': os.path.getsize(path), 'version': ver}
    if ver != 30:
        info['error'] = 'BSP version %d (ожидалось 30)' % ver
        return info
    eo, el = lumps[LUMP_ENTITIES]
    etext = data[eo:eo + el].split(b'\0')[0].decode('latin-1')
    ents = parse_entities(etext)
    info['n_entities'] = len(ents)
    ws = dict(ents[0]) if ents else {}
    info['worldspawn'] = {k: v for k, v in ws.items()}
    wad_raw = ws.get('wad', '')
    wads = [w for w in wad_raw.replace('\\', '/').split(';') if w.strip()]
    info['wad_raw'] = wad_raw
    info['wads'] = [w.strip().split('/')[-1] for w in wads]
    info['wad_paths'] = [w.strip() for w in wads]
    info['skyname'] = ws.get('skyname', '')
    info['skyname_effective'] = ws.get('skyname') or 'desert'
    to, tl = lumps[LUMP_TEXTURES]
    tex = parse_textures(data, to, tl)
    info['textures'] = [{'name': n, 'w': w, 'h': h, 'embedded': e} for (n, w, h, e) in tex]
    # ресурсы сущностей
    res = []
    classes = {}
    cd = []
    for ent in ents:
        d = {}
        for k, v in ent:
            d.setdefault(k, v)
        cls = d.get('classname', '')
        classes[cls] = classes.get(cls, 0) + 1
        for k, v in ent:
            kl = k.lower()
            if kl in SKIP_KEYS or not v:
                continue
            vl = v.lower().strip()
            if kl == 'model':
                if vl.startswith('*'):
                    continue
                if vl.endswith(('.mdl', '.spr', '.bsp')) or '.' in vl:
                    res.append((cls, k, v, 'model' if vl.endswith('.mdl') else ('sprite' if vl.endswith('.spr') else 'other')))
                continue
            if cls == 'ambient_generic' and kl == 'message':
                if v.startswith(('!', '#')):
                    res.append((cls, k, v, 'sentence'))
                else:
                    res.append((cls, k, v, 'sound'))
                continue
            if kl in ('noise', 'noise1', 'noise2', 'noise3', 'movesnd', 'stopsnd', 'sounds', 'message') and vl.endswith(('.wav', '.mp3', '.ogg')):
                res.append((cls, k, v, 'sound'))
                continue
            if vl.endswith(RES_EXT) and re.match(r'^[\w\-./\\ ]+$', v):
                ext = vl.rsplit('.', 1)[-1]
                kind = {'wav': 'sound', 'mp3': 'sound', 'ogg': 'sound', 'spr': 'sprite', 'mdl': 'model',
                        'tga': 'other', 'bmp': 'other', 'txt': 'other', 'res': 'res', 'wad': 'wad'}.get(ext, 'other')
                res.append((cls, k, v, kind))
        if cls in ('trigger_cdaudio', 'target_cdaudio'):
            cd.append({'classname': cls, 'track': d.get('health', ''), 'targetname': d.get('targetname', '')})
    info['entity_resources'] = [{'classname': c, 'key': k, 'value': v, 'kind': kind} for (c, k, v, kind) in res]
    info['cdaudio'] = cd
    info['classes'] = classes
    return info


# ---------------------------------------------------------------- WAD3
def parse_wad(path):
    """Возвращает {имя_lower: (имя, тип, ширина, высота)} или raise"""
    with open(path, 'rb') as f:
        data = f.read()
    magic = data[:4]
    if magic not in (b'WAD3', b'WAD2'):
        raise ValueError('не WAD3: %r' % magic)
    n, tab = struct.unpack_from('<ii', data, 4)
    out = {}
    for i in range(n):
        fpos, dsize, size, typ, comp = struct.unpack_from('<iiibb', data, tab + 32 * i)
        name = data[tab + 32 * i + 16: tab + 32 * i + 32].split(b'\0')[0].decode('latin-1')
        w = h = 0
        if typ == 0x43 and comp == 0 and fpos + 24 <= len(data):
            w, h = struct.unpack_from('<II', data, fpos + 16)
        out[name.lower()] = (name, typ, w, h)
    return out


# ---------------------------------------------------------------- файловое дерево
class Tree:
    """Дерево HL: ищет файл относительно HL\\cstrike, затем HL\\valve (регистронезависимо, возвращает РЕАЛЬНЫЙ регистр имени)."""

    def __init__(self, root):
        self.root = root

    def _find_ci(self, rel):
        cur = self.root
        for part in rel.replace('\\', '/').split('/'):
            if not part:
                continue
            try:
                ents = os.listdir(cur)
            except OSError:
                return None
            hit = [e for e in ents if e.lower() == part.lower()]
            if not hit:
                return None
            exact = [e for e in hit if e == part]
            cur = os.path.join(cur, exact[0] if exact else hit[0])
        return cur if os.path.isfile(cur) else None

    def _real_rel(self, p):
        return os.path.relpath(p, self.root).replace(os.sep, '/')

    def find(self, rel):
        """rel относительно папки игры (cstrike, затем valve). Возвращает (rel_HL_реальный, abs) или None"""
        for game in ('cstrike', 'valve'):
            p = self._find_ci(game + '/' + rel)
            if p:
                return self._real_rel(p), p
        return None

    def exact(self, rel_hl):
        p = self._find_ci(rel_hl)
        return (self._real_rel(p), p) if p else None


# ---------------------------------------------------------------- проверка форматов файлов
def check_mdl(path):
    """Возвращает (ok, note, extra_files[])"""
    with open(path, 'rb') as f:
        d = f.read()
    if len(d) < 244:
        return True, 'stub %d байт' % len(d), []
    if d[:4] != b'IDST':
        return False, 'не IDST (%r)' % d[:4], []
    ver = struct.unpack_from('<i', d, 4)[0]
    numtex, texidx = struct.unpack_from('<ii', d, 180)
    numseqgroups, seqgroupidx = struct.unpack_from('<ii', d, 172)
    numbodyparts = struct.unpack_from('<i', d, 204)[0]
    numbones = struct.unpack_from('<i', d, 140)[0]
    extra = []
    note = 'IDST v%d, tex=%d, seqgroups=%d, bones=%d, bodyparts=%d' % (ver, numtex, numseqgroups, numbones, numbodyparts)
    base = os.path.basename(path)[:-4]
    # движок сам строит имена: <имя>T.mdl (текстуры) и <имя>NN.mdl (анимации seq-групп NN>=1)
    if numtex == 0:
        if numbones > 0 and numbodyparts > 0:
            extra.append(('T', base + 'T.mdl'))
        else:
            note += ' (пустая модель-заглушка без костей/геометрии, как none.mdl - T.mdl не нужен)'
    for i in range(1, max(0, numseqgroups)):
        extra.append(('seq', '%s%02d.mdl' % (base, i)))
    return ver == 10, note, extra


def check_wav(path):
    with open(path, 'rb') as f:
        d = f.read(4096)
    if d[:4] != b'RIFF' or d[8:12] != b'WAVE':
        return False, 'не RIFF/WAVE'
    pos = 12
    fmt = None
    while pos + 8 <= len(d):
        cid = d[pos:pos + 4]
        sz = struct.unpack_from('<I', d, pos + 4)[0]
        if cid == b'fmt ':
            tag, ch, rate, _, _, bits = struct.unpack_from('<HHIIHH', d, pos + 8)
            fmt = (tag, ch, rate, bits)
            break
        pos += 8 + sz + (sz & 1)
    if not fmt:
        return False, 'нет fmt'
    tag, ch, rate, bits = fmt
    note = 'PCM' if tag == 1 else 'формат 0x%x (НЕ PCM)' % tag
    note += ' %dch %dHz %dbit' % (ch, rate, bits)
    return tag == 1 and bits in (8, 16), note


def check_tga(path):
    with open(path, 'rb') as f:
        d = f.read(18)
    if len(d) < 18:
        return False, 'обрезан'
    idlen, cmt, itype = d[0], d[1], d[2]
    w, h = struct.unpack_from('<HH', d, 12)
    bpp = d[16]
    note = 'TGA type%d %dx%d %dbpp' % (itype, w, h, bpp)
    ok = itype in (2, 10) and bpp in (24, 32)
    if itype == 10:
        note += ' (RLE)'
    return ok, note


def check_spr(path):
    with open(path, 'rb') as f:
        d = f.read(16)
    if d[:4] != b'IDSP':
        return False, 'не IDSP'
    return True, 'IDSP v%d' % struct.unpack_from('<i', d, 4)[0]


def sound_candidates(v):
    v = v.replace('\\', '/').lstrip('/')
    if v.lower().startswith('sound/'):
        return [v, v[6:]]
    return ['sound/' + v]


STOCK_WADS = {'cstrike.wad', 'decals.wad', 'halflife.wad', 'liquids.wad', 'xeno.wad', 'gfx.wad', 'cached.wad',
              'fonts.wad', 'spraypaint.wad', 'tempdecal.wad', 'cs_dust.wad', 'cs_747.wad', 'cs_assault.wad',
              'cs_bdog.wad', 'cs_cbble.wad', 'cs_havana.wad', 'cs_office.wad', 'de_airstrip.wad', 'de_aztec.wad',
              'de_piranesi.wad', 'de_storm.wad', 'de_vertigo.wad', 'itsitaly.wad', 'n0th1ng.wad', 'prodigy.wad',
              'torntextures.wad', 'tswad.wad', 'chateau.wad', 'cstraining.wad', 'ajawad.wad'}


def md5(path):
    import hashlib
    h = hashlib.md5()
    with open(path, 'rb') as f:
        for ch in iter(lambda: f.read(1 << 20), b''):
            h.update(ch)
    return h.hexdigest()


def check_map(name, info, tree, wad_cache):
    """Возвращает (rows, rep). rows = (map, file_rel_HL, type, exists, size, note)"""
    rows = []
    rep = {'map': name, 'problems': [], 'warnings': [], 'case_warnings': [], 'notes': []}

    def add(rel, typ, found, note='', size=''):
        rows.append((name, rel, typ, found, str(size), note))

    def case_check(requested_rel, real_rel):
        """requested_rel/real_rel - пути относительно HL. Возвращает пометку если регистр отличается."""
        if requested_rel != real_rel and requested_rel.lower() == real_rel.lower():
            rep['case_warnings'].append('в карте "%s", на диске "%s"' % (requested_rel, real_rel))
            return '; РЕГИСТР: в карте "%s" (на Linux не найдётся)' % requested_rel.split('/', 1)[-1]
        return ''

    # --- bsp
    b = tree.exact('cstrike/maps/%s.bsp' % name)
    add('cstrike/maps/%s.bsp' % name, 'bsp', 'yes' if b else 'no', 'BSP v%s, entities=%s' % (info.get('version'), info.get('n_entities')), info.get('size', ''))

    # --- WAD
    textures = info.get('textures', [])
    ext = [t for t in textures if not t['embedded'] and t['name'] != '<-1>']
    emb = [t for t in textures if t['embedded']]
    rep['n_textures'] = len(textures)
    rep['n_embedded'] = len(emb)
    rep['n_external'] = len(ext)
    ext_names = {}
    for t in ext:
        ext_names.setdefault(t['name'].lower(), t['name'])
    wad_content, wad_found, wad_req = {}, {}, {}
    for w in info.get('wads', []):
        hit = None
        for g in ('cstrike', 'valve'):
            r = tree.exact('%s/%s' % (g, w))
            if r:
                hit = r
                wad_req[w] = '%s/%s' % (g, w)
                break
        wad_found[w] = hit
        if hit:
            if hit[1] not in wad_cache:
                try:
                    wad_cache[hit[1]] = parse_wad(hit[1])
                except Exception as e:
                    wad_cache[hit[1]] = e
            wad_content[w] = wad_cache[hit[1]]
    tex_map = {}
    for w, c in wad_content.items():
        if isinstance(c, Exception):
            continue
        for tl in ext_names:
            if tl in c:
                tex_map.setdefault(tl, []).append(w)
    used = {}
    for tl, ws in tex_map.items():
        for w in ws:
            used.setdefault(w, set()).add(tl)
    first = {}
    for tl in ext_names:
        for w in info.get('wads', []):
            c = wad_content.get(w)
            if c and not isinstance(c, Exception) and tl in c:
                first.setdefault(w, set()).add(tl)
                break
    rep['wads'] = []
    for w in info.get('wads', []):
        hit = wad_found.get(w)
        c = wad_content.get(w)
        rel = hit[0] if hit else 'cstrike/' + w
        sz = os.path.getsize(hit[1]) if hit else ''
        cu, cf = len(used.get(w, ())), len(first.get(w, ()))
        extra = ''
        if not hit:
            status = 'NOT_FOUND'
            note = '[НЕ НУЖЕН] WAD в ключе wad, но на диске нет ни в cstrike, ни в valve (путь автора: %s)' % (([p for p in info['wad_paths'] if p.replace('\\', '/').split('/')[-1] == w] or [''])[0])
            note += '; текстур карты от него не требуется (все %d внешних найдены в других WAD или их нет) - лишняя запись' % len(ext_names)
            if not ext_names:
                note = note.replace('все 0 внешних найдены в других WAD или их нет', 'у карты нет внешних текстур')
        elif isinstance(c, Exception):
            status = 'BAD'
            note = 'не читается: %s' % c
        else:
            status = 'OK'
            extra = case_check(wad_req[w], hit[0])
            note = 'нужен: содержит %d из %d внешних текстур карты (из них первым по порядку %d); всего текстур в WAD: %d' % (cu, len(ext_names), cf, len(c))
            if cu == 0:
                note = '[НЕ НУЖЕН ЭТОЙ КАРТЕ] 0 из %d внешних текстур карты; всего в WAD: %d' % (len(ext_names), len(c))
            note += extra
            if w.lower() in STOCK_WADS:
                note += '; stock-WAD (есть у любого игрока CS 1.6)'
        rep['wads'].append({'wad': w, 'status': status, 'rel': rel, 'size': sz, 'used': cu, 'first': cf,
                            'in_valve': bool(hit and hit[0].startswith('valve/')), 'textures_used': sorted(used.get(w, ()))})
        add(rel, 'wad', 'yes' if hit else 'no', note, sz)
    missing = sorted(n for tl, n in ext_names.items() if tl not in tex_map)
    rep['external_missing'] = missing
    rep['external_total'] = len(ext_names)
    if missing:
        rep['problems'].append('нет в WAD: %d из %d внешних текстур: %s' % (len(missing), len(ext_names), ', '.join(missing[:25]) + (' ...' if len(missing) > 25 else '')))
        for m in missing:
            add('<texture>:' + m, 'other', 'no', 'внешняя текстура не найдена ни в одном WAD из ключа wad', '')
    for w in rep['wads']:
        if w['status'] == 'BAD':
            rep['problems'].append('WAD %s: не читается' % w['wad'])
        elif w['status'] == 'NOT_FOUND':
            # не проблема, если все внешние текстуры карты нашлись в других WAD (missing пуст) - иначе уже есть проблема выше
            rep['notes'].append('WAD %s указан в карте, но не установлен (карте не нужен)' % w['wad'])

    # --- скайбокс
    sky = info.get('skyname_effective', 'desert')
    sky_rep = {'name': sky, 'faces': {}, 'ok': True, 'md5': {}}
    for face in ('up', 'dn', 'lf', 'rt', 'ft', 'bk'):
        got = None
        for e in ('tga', 'bmp'):
            r = tree.find('gfx/env/%s%s.%s' % (sky, face, e))
            if r:
                got = r
                break
        if got:
            sz = os.path.getsize(got[1])
            note = 'скайбокс %s, грань %s' % (sky, face)
            if got[1].lower().endswith('.tga'):
                ok, tn = check_tga(got[1])
                note += '; ' + tn + ('' if ok else ' - ПРОБЛЕМА формата')
                if not ok:
                    rep['warnings'].append('скайбокс %s%s: %s' % (sky, face, tn))
            reqname = 'cstrike/gfx/env/%s%s.tga' % (sky, face)
            note += case_check(reqname, got[0]) if got[0].startswith('cstrike/') else ''
            add(got[0], 'sky', 'yes', note, sz)
            sky_rep['faces'][face] = got[0]
            sky_rep['md5'][face] = md5(got[1])
        else:
            add('cstrike/gfx/env/%s%s.tga' % (sky, face), 'sky', 'no', 'скайбокс %s, грань %s - ФАЙЛА НЕТ' % (sky, face), '')
            sky_rep['faces'][face] = None
            sky_rep['ok'] = False
    rep['sky'] = sky_rep
    if not sky_rep['ok']:
        rep['problems'].append('скайбокс %s: нет граней %s' % (sky, ','.join(f for f, v in sky_rep['faces'].items() if not v)))
    if not info.get('skyname'):
        rep['notes'].append('skyname не задан -> по умолчанию desert')

    # --- служебные файлы карты
    for rel, typ, descr in (('maps/%s.res' % name, 'res', '.res (список ресурсов для скачивания)'),
                            ('maps/%s.txt' % name, 'other', 'описание карты/брифинг (необязательно)'),
                            ('maps/%s_detail.txt' % name, 'detail', 'detail-текстуры')):
        r = tree.find(rel)
        if r:
            add(r[0], typ, 'yes', descr, os.path.getsize(r[1]))
        else:
            add('cstrike/' + rel, typ, 'no', '[ОПЦИОНАЛЬНО] ' + descr + ': отсутствует, карте не нужен', '')
    r = tree.find('maps/%s.res' % name)
    rep['res_entries'] = []
    if r:
        with open(r[1], 'rb') as f:
            for line in f.read().decode('latin-1').splitlines():
                line = line.split('//')[0].strip()
                if not line:
                    continue
                rep['res_entries'].append(line)
                rr = tree.find(line.replace('\\', '/'))
                note = 'перечислен в maps/%s.res' % name
                if rr:
                    requested = ('cstrike/' if rr[0].startswith('cstrike/') else 'valve/') + line.replace('\\', '/')
                    note += case_check(requested, rr[0])
                add(rr[0] if rr else 'cstrike/' + line, 'res', 'yes' if rr else 'no', note,
                    os.path.getsize(rr[1]) if rr else '')
                if not rr:
                    rep['problems'].append('.res: нет файла %s' % line)
    r = tree.find('maps/%s_detail.txt' % name)
    if r:
        with open(r[1], 'rb') as f:
            for line in f.read().decode('latin-1').splitlines():
                toks = line.split()
                if len(toks) >= 2 and not line.strip().startswith('//'):
                    dn = toks[1]
                    rr = tree.find('gfx/%s' % dn)
                    add(rr[0] if rr else 'cstrike/gfx/' + dn, 'detail', 'yes' if rr else 'no', 'detail-текстура для %s' % toks[0], os.path.getsize(rr[1]) if rr else '')
                    if not rr:
                        rep['problems'].append('detail: нет %s' % dn)

    # --- ресурсы сущностей
    seen = set()
    rep['resources'] = []
    extra_queue = []
    for er in info.get('entity_resources', []):
        v = er['value'].replace('\\', '/').strip()
        kind = er['kind']
        key = (kind, v.lower())
        if key in seen:
            continue
        seen.add(key)
        if kind == 'sentence':
            add('<sentence>' + v, 'sound', 'yes', '%s.%s: sentence/group из sentences.txt, не файл' % (er['classname'], er['key']), '')
            continue
        cands = sound_candidates(v) if kind == 'sound' else [v]
        found, matched = None, cands[0]
        for c in cands:
            found = tree.find(c)
            if found:
                matched = c
                break
        typ = {'sound': 'sound', 'model': 'model', 'sprite': 'sprite'}.get(kind, 'other')
        note = '%s.%s' % (er['classname'], er['key'])
        if found:
            note += '; в valve (есть у всех)' if found[0].startswith('valve/') else '; в cstrike'
            requested = ('cstrike/' if found[0].startswith('cstrike/') else 'valve/') + matched
            note += case_check(requested, found[0])
            chk = ''
            try:
                if typ == 'model':
                    ok, tn, ex = check_mdl(found[1])
                    chk = tn
                    if not ok:
                        rep['warnings'].append('%s: %s' % (found[0], tn))
                    for kind2, fn in ex:
                        d = os.path.dirname(cands[0])
                        fn2 = fn if '/' in fn else (d + '/' + fn if d else fn)
                        extra_queue.append((found[0], fn2.replace('\\', '/')))
                elif typ == 'sound':
                    ok, tn = check_wav(found[1])
                    chk = tn
                    if not ok:
                        rep['warnings'].append('%s: %s' % (found[0], tn))
                elif typ == 'sprite':
                    ok, tn = check_spr(found[1])
                    chk = tn
                    if not ok:
                        rep['warnings'].append('%s: %s' % (found[0], tn))
            except Exception as e:
                chk = 'ошибка разбора: %s' % e
            if chk:
                note += '; ' + chk
            add(found[0], typ, 'yes', note, os.path.getsize(found[1]))
            rep['resources'].append({'rel': found[0], 'type': typ, 'exists': True})
        else:
            add('cstrike/' + cands[0], typ, 'no', note + ' - ФАЙЛА НЕТ ни в cstrike, ни в valve', '')
            rep['resources'].append({'rel': 'cstrike/' + cands[0], 'type': typ, 'exists': False})
            rep['problems'].append('нет %s (%s)' % (cands[0], note))
    for parent, fn in extra_queue:
        found = tree.find(fn)
        if found:
            add(found[0], 'model', 'yes', 'часть модели (текстуры T.mdl / seq-группа) для ' + parent, os.path.getsize(found[1]))
        else:
            add('cstrike/' + fn, 'model', 'no', 'часть модели (T.mdl/seq) для %s - ФАЙЛА НЕТ' % parent, '')
            rep['problems'].append('нет %s (внешние текстуры/анимации для %s)' % (fn, parent))
    for c in info.get('cdaudio', []):
        add('<cdaudio track %s>' % c['track'], 'other', 'yes', '%s: CD-трек %s (в CS 1.6 без CD не играет, файл не нужен)' % (c['classname'], c['track']), '')

    # --- радар
    for e in ('bmp', 'txt'):
        r = tree.find('overviews/%s.%s' % (name, e))
        if r:
            add(r[0], 'overview', 'yes', 'радар' if e == 'bmp' else 'настройки радара', os.path.getsize(r[1]))
        else:
            add('cstrike/overviews/%s.%s' % (name, e), 'overview', 'no', '[ОПЦИОНАЛЬНО] радар: нет файла (радар на этой карте пустой; превью master_menu берётся из metahook/maps)', '')

    # --- боты yapb + spawns csdm + nav + превью
    g = tree.exact('cstrike/addons/yapb/data/graph/%s.graph' % name)
    if g:
        note = 'граф ботов yapb'
        try:
            with open(g[1], 'rb') as f:
                hd = f.read(16)
            note += '; magic=%r' % hd[:4]
        except Exception:
            pass
        add(g[0], 'bot_graph', 'yes', note, os.path.getsize(g[1]))
    else:
        add('cstrike/addons/yapb/data/graph/%s.graph' % name, 'bot_graph', 'no', '[КРИТИЧНО для ботов] граф ботов yapb отсутствует - боты на карте не будут ходить', '')
        rep['problems'].append('нет графа yapb (боты не смогут играть)')
    sp = tree.exact('cstrike/addons/amxmodx/configs/csdm/spawns/%s.spawns.cfg' % name)
    if sp:
        add(sp[0], 'other', 'yes', 'CSDM-спавны для карты', os.path.getsize(sp[1]))
    else:
        add('cstrike/addons/amxmodx/configs/csdm/spawns/%s.spawns.cfg' % name, 'other', 'no', '[ОПЦИОНАЛЬНО] CSDM-спавны отсутствуют (CSDM возьмёт стандартные точки карты)', '')
        rep['warnings'].append('нет CSDM spawns')
    nav = tree.exact('cstrike/maps/%s.nav' % name)
    if nav:
        add(nav[0], 'other', 'yes', '.nav (навигация CZ-ботов, для yapb не нужен)', os.path.getsize(nav[1]))
    pv = None
    for e in ('png', 'jpg'):
        r = tree.exact('cstrike/metahook/maps/%s.%s' % (name, e))
        if r:
            if pv is None:
                pv = r
            add(r[0], 'preview', 'yes', 'превью карты для master_menu (png приоритетнее jpg)', os.path.getsize(r[1]))
    if pv is None:
        add('cstrike/metahook/maps/%s.png' % name, 'preview', 'no', '[ОПЦИОНАЛЬНО] превью для master_menu отсутствует (будет overview или заглушка)', '')
        rep['warnings'].append('нет превью')
    return rows, rep


def read_mapcycle(path):
    out = []
    with open(path, 'rb') as f:
        for line in f.read().decode('latin-1').splitlines():
            line = line.split('//')[0].split(';')[0].strip()
            if line:
                out.append(line.split()[0])
    return out


def main():
    ap = argparse.ArgumentParser(description='Зависимости карт GoldSrc/CS1.6 (только чтение)')
    ap.add_argument('cmd', choices=['parse', 'check', 'full'])
    ap.add_argument('--hl', required=True, help='корень Half-Life (с подпапками cstrike, valve)')
    ap.add_argument('--maps', help='карты через запятую')
    ap.add_argument('--mapcycle', help='путь к mapcycle.txt (относительно --hl или абсолютный)')
    ap.add_argument('--parsed', default='parsed.json')
    ap.add_argument('--out', default='parsed.json')
    ap.add_argument('--tsv', default='C_map_files.tsv')
    ap.add_argument('--json', default='report.json')
    a = ap.parse_args()

    maps = []
    if a.maps:
        maps = [m.strip() for m in a.maps.split(',') if m.strip()]
    if a.mapcycle:
        mp = a.mapcycle if os.path.isabs(a.mapcycle) else os.path.join(a.hl, a.mapcycle)
        maps += read_mapcycle(mp)
    seen = set()
    maps = [m for m in maps if not (m in seen or seen.add(m))]

    if a.cmd in ('parse', 'full'):
        res = {}
        for m in maps:
            p = os.path.join(a.hl, 'cstrike', 'maps', m + '.bsp')
            if not os.path.isfile(p):
                res[m] = {'error': 'bsp not found: ' + p}
                continue
            res[m] = parse_bsp(p)
        if a.cmd == 'parse':
            with open(a.out, 'w', encoding='utf-8') as f:
                json.dump(res, f, ensure_ascii=False, indent=1)
            print('parsed %d maps -> %s' % (len(res), a.out))
            return
        parsed = res
    else:
        with open(a.parsed, encoding='utf-8') as f:
            parsed = json.load(f)

    tree = Tree(a.hl)
    wad_cache = {}
    allrows, reps = [], {}
    for m, info in parsed.items():
        if 'error' in info:
            allrows.append((m, 'cstrike/maps/%s.bsp' % m, 'bsp', 'no', '', info['error']))
            reps[m] = {'map': m, 'problems': [info['error']]}
            continue
        rows, rep = check_map(m, info, tree, wad_cache)
        allrows += rows
        reps[m] = rep
    with open(a.tsv, 'w', encoding='utf-8') as f:
        f.write('map\tfile_rel_HL\ttype\texists\tsize\tnote\n')
        for r in allrows:
            f.write('\t'.join(str(x).replace('\t', ' ').replace('\n', ' ') for x in r) + '\n')
    with open(a.json, 'w', encoding='utf-8') as f:
        json.dump(reps, f, ensure_ascii=False, indent=1)
    bad = [m for m, r in reps.items() if r.get('problems')]
    print('maps: %d, with problems: %d -> %s' % (len(reps), len(bad), ', '.join(bad)))
    for m in bad:
        for p in reps[m]['problems']:
            print('  [%s] %s' % (m, p))
    case_warns = [m for m, r in reps.items() if r.get('case_warnings')]
    print('maps with case warnings: %d -> %s' % (len(case_warns), ', '.join(case_warns)))
    for m in case_warns:
        for w in reps[m]['case_warnings']:
            print('  [%s] %s' % (m, w))


if __name__ == '__main__':
    main()
