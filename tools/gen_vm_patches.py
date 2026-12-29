#!/usr/bin/env python3
"""The picture patches of Mario Party 1 and 2 (engines/mp1|mp2/patches: widescreen and the like, our own code) for the
interpreter that plays their minigames on Mario Party 3's engine: their compiled objects linked at 0x80200000 of the game's
memory (its window, src/src/game/ultimate_vm.cpp), and the hooks of us.toml that go with them.

    python tools/gen_vm_patches.py        (after build_mp1.cmd / build_mp2.cmd have compiled the objects)

Writes src/src/game/vm_patches_mp1.inl and _mp2.inl. No game data in either: the ROM is only read for the overlays' numbers.
"""
import glob, os, re, struct, subprocess, sys
LL = os.environ.get('LLVM', 'D:/Software/portable-llvm/LLVM-19.1.3-Windows-X64/bin')
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
TMP = 'tmp/vmp'
os.makedirs(TMP, exist_ok=True)
# Hooks of ours that no patch of theirs has (ultimate_vm.cpp, part_matrix).
OWN = {'mp1': [
    '    { 14, 0x800F83EC, [](uint8_t* rdram, recomp_context* ctx) {  ctx->r5 = wide_name(rdram, 0, ctx->r5); } }, // func_800F8378_FaceLift (by hand)',
    '    { 14, 0x800F841C, [](uint8_t* rdram, recomp_context* ctx) {  ctx->r5 = wide_name(rdram, 1, ctx->r5); } }, // func_800F8378_FaceLift (by hand)',
    '    { 14, 0x800F844C, [](uint8_t* rdram, recomp_context* ctx) {  ctx->r5 = wide_name(rdram, 2, ctx->r5); } }, // func_800F8378_FaceLift (by hand)',
    '    { 14, 0x800F847C, [](uint8_t* rdram, recomp_context* ctx) {  ctx->r5 = wide_name(rdram, 3, ctx->r5); } }, // func_800F8378_FaceLift (by hand)',
    '    { 29, 0x800F7858, [](uint8_t* rdram, recomp_context* ctx) {  bobsled_riders(rdram); } }, // func_800F6F20_BobsledRun (by hand)',
    '    { 35, 0x800FC1E4, [](uint8_t* rdram, recomp_context* ctx) {  ctx->r17 = part_matrix(rdram, ctx->r21, ctx->r19); } }, // func_800FC0A0_CraneGame (by hand)',
    '    { 35, 0x800FD548, [](uint8_t* rdram, recomp_context* ctx) {  ctx->r5 = part_matrix(rdram, ctx->r18, ctx->r17); } }, // func_800FD3D0_CraneGame (by hand)',
]}
NATIVE = 0x8F100000
GAMES = {
    'mp1': dict(files='widescreen crazy_cutter sea_filter water_edge paddle_battle cast_aways instructions background'.split(),
                rom='roms/marioparty.us.z64', table=0xC2874, ovl=0x800F65E0),
    'mp2': dict(files='widescreen crazy_cutters lights_out sea_filter background'.split(),
                rom='roms/marioparty2.us.z64', table=0xC9474, ovl=0x80102800),
}
# A native by another name here.
SAME = {'recomp_zoom_2d_backgrounds': 'recomp_bg_zoom_2d', 'play_aspect_ratio': 'mp_play_aspect_ratio'}
HOST_SAME = {'mp2_play_widening': 'mp3_play_widening'}
# What Mario Party 3's own patches do for them (the cameras, the text), or nothing to do with a minigame.
NOT = {'func_800204C0_210C0', 'func_8002064C_2124C', 'func_8001D658', 'func_8001D7DC', 'func_8005AAC0_5B6C0', 'OvlLoad'}
# Hooks that are done in another way here (mpu_vm_who.h), or belong to scenes that are not played here.
NOT_HOOK = re.compile(r'mpu_for_player|widescreen_bobsled_racers|mpu_dance_step|mp_board_movement_fast|netplay_|game_cpu_count|func_800F7758|party_ending|mp_wipe|mp_model_slot|mp_hud_hand|mp2_character')
SCENES_NOT = re.compile(r'Title|MinigameParkSetup|Credits|name_(?!4A)|AdventureMode|BowsersMagma|StaffScene|UnknownRes|MushroomShop|EndingScene|MinigameHouse|PressStart|GameModeOver|BoardTest')
MAIN_HOOK = re.compile(r'sea_filter|widescreen_')
MAIN_NOT = re.compile(r'board_shown|island|credits|roulette')

def run(*a):
    r = subprocess.run(a, capture_output=True, text=True)
    if r.returncode: sys.exit(r.stderr[:3000])
    return r.stdout

def known():
    """What the main program has: the natives and the patches' functions."""
    have = set(re.findall(r'void (\w+)\(uint8_t\* rdram, recomp_context\* ctx\)', open('src/RecompiledPatches/funcs.h', encoding='utf8').read()))
    host = {}
    for f in glob.glob('src/src/**/*.cpp', recursive=True) + glob.glob('src/lib/mario-party-engine/src/**/*.cpp', recursive=True) + glob.glob('src/src/**/*.inl', recursive=True):
        if 'vm_patches_' in f: continue
        t = open(f, encoding='utf8', errors='replace').read()
        have |= set(re.findall(r'^extern "C" void (\w+)\(uint8_t\* ?\w*, recomp_context\* ?\w*\)', t, re.M))
        for m in re.finditer(r'^(?:extern "C" )?([\w:]+[ \*]+)((?:mp[123]?|mpu|recomp)_\w+)\(([^)]*)\)\s*\{', t, re.M): host[m[2]] = m[1]
        have |= set(re.findall(r'^void ((?:mp|recomp|netplay|os)\w+)\(uint8_t\* ?\w*, recomp_context\* ?\w*\)', t, re.M))
    return have, host

HAVE, HOST = known()

def hooks(g):
    out = []
    for b in re.split(r'\n\[\[', open(f'engines/{g}/us.toml', encoding='utf8').read()):
        if not b.startswith('patches.hook'): continue
        f = re.search(r'func = "([^"]+)"', b)[1]
        v = re.search(r'before_vram = (0x\w+)', b)
        t = re.search(r'text = """(.*?)"""', b, re.S) or re.search(r'text = "((?:[^"\\]|\\.)*)"', b) or re.search(r"text = '(.*?)'", b, re.S)
        if v and t: out.append((f, int(v[1], 16), t[1]))
    return out

def one(g):
    cfg = GAMES[g]
    rom = open(cfg['rom'], 'rb').read()
    ovl_at = {}
    for n in range(0x80):
        a, b, v = struct.unpack('>III', rom[cfg['table'] + n * 0x24:][:12])
        if v != cfg['ovl']: break
        ovl_at[a] = n
    syms, sect, ovl = {}, {}, {}
    sec = None
    for t in glob.glob(f'engines/{g}/syms/*.toml'):
        for l in open(t, encoding='utf8'):
            m = re.match(r'name = "(.*)"', l.strip())
            if m: sec = m[1]
            m = re.match(r'rom = (0x\w+)', l.strip())
            if m and int(m[1], 16) in ovl_at: ovl[sec] = ovl_at[int(m[1], 16)]
            m = re.search(r'name = "([^"]+)", vram = (0x[0-9A-Fa-f]+)', l)
            if m and m[1] not in syms: syms[m[1]] = int(m[2], 16); sect[m[1]] = sec
    objs = [f'engines/{g}/patches/{f}.o' for f in cfg['files']]
    defined, need = set(), set()
    for o in objs:
        for l in run(LL + '/llvm-readelf.exe', '-s', '--wide', o).splitlines():
            p = l.split()
            if len(p) == 8 and p[4] == 'GLOBAL': (need if p[6] == 'UND' else defined).add(p[7])
    natives, lines = [], []
    for s in sorted(need - defined):
        n = SAME.get(s, s)
        if n in HAVE and s not in syms:
            lines.append(f'{s} = {NATIVE + 4 * len(natives):#x};'); natives.append(n)
        elif s in syms: lines.append(f'{s} = {syms[s]:#x};')
        else: sys.exit(f'{g}: {s} is nowhere')
    open(f'{TMP}/{g}.syms.ld', 'w').write('\n'.join(lines))
    open(f'{TMP}/{g}.ld', 'w').write('''SECTIONS {
    . = 0x80200000;
    .text : { *(.text*) *(.recomp_patch*) *(.recomp_force_patch*) *(.recomp_export*) *(.recomp_event*) }
    .rodata : { *(.rodata*) }
    .data : { *(.patch_state*) *(.netplay_state*) *(.data*) }
    ASSERT(. <= 0x802F0000, "too much code")
    . = 0x80300000;
    .bss (NOLOAD) : { *(.bss*) *(COMMON) }
    ASSERT(. <= 0x803FFF00, "too many variables")
    .symtab 0 : { *(.symtab) } .strtab 0 : { *(.strtab) } .shstrtab 0 : { *(.shstrtab) }
    /DISCARD/ : { *(*); }
}''')
    elf = f'{TMP}/{g}.elf'
    run(LL + '/ld.lld.exe', *objs, '-nostdlib', '-T', f'{TMP}/{g}.ld', '-T', f'{TMP}/{g}.syms.ld', '--emit-relocs', '-o', elf)
    e = open(elf, 'rb').read()
    shoff, = struct.unpack('>I', e[32:36]); n, = struct.unpack('>H', e[48:50])
    S = [struct.unpack('>10I', e[shoff + k * 40:][:40]) for k in range(n)]
    names = S[struct.unpack('>H', e[50:52])[0]]
    nm = lambda o, t: e[t[4] + o:e.index(b'\0', t[4] + o)].decode()
    image, bss_end = {}, 0x80300000
    for s in S:
        if s[1] == 1 and s[3] >= 0x80200000:
            for k in range(0, (s[5] + 3) & ~3, 4): image[s[3] + k] = int.from_bytes(e[s[4] + k:s[4] + min(k + 4, s[5])].ljust(4, b'\0'), 'big')
        if s[1] == 8: bss_end = max(bss_end, s[3] + s[5])
    top = max(image) + 4
    words = [image.get(a, 0) for a in range(0x80200000, top, 4)]
    pointers, his, code = [], set(), next(s for s in S if nm(s[0], names) == '.text')
    for s in S:
        if s[1] != 9: continue
        for k in range(s[4], s[4] + s[5], 8):
            at, info = struct.unpack('>II', e[k:k + 8])
            if info & 255 == 5: his.add(at)
            if info & 255 == 2 and at >= 0x80200000: pointers.append((at - 0x80200000) // 4)
    # `lui`: 1 in the unused field for an address of the window; 0x8000 written out in the
    # source may be a number or an address, which `run` finds out by itself as for the ROM's.
    for k in range(code[5] // 4):
        if words[k] >> 26 == 15: words[k] |= (1 if 0x80200000 + k * 4 in his or 0x8001 <= words[k] & 0xFFFF < 0x8040 else 0) << 21
    where, patches = {}, []
    symtab = next(s for s in S if s[1] == 2); strs = S[symtab[6]]
    for k in range(symtab[4], symtab[4] + symtab[5], 16):
        st, val, size, info, _, shn = struct.unpack('>IIIBBH', e[k:k + 16])
        if val >= 0x80200000 and val < 0x80400000 and nm(st, strs): where[nm(st, strs)] = val
    patched = set()
    for o in objs:
        out = run(LL + '/llvm-readelf.exe', '-s', '-S', '--wide', o)
        idx = {m[1] for m in re.finditer(r'\[\s*(\d+)\] \.recomp_(?:force_)?patch', out)}
        patched |= {l.split()[7] for l in out.splitlines() if len(l.split()) == 8 and l.split()[3] == 'FUNC' and l.split()[6] in idx}
    for f in sorted(patched - NOT):
        if f not in syms: print(f'{g}: patch of {f}: not a function of the game'); continue
        patches.append((ovl.get(sect[f], -1) if syms[f] >= cfg['ovl'] else -1, syms[f], where[f], f))
    # The hooks.
    hk, protos, skipped = [], {}, []
    for f, v, t in hooks(g):
        t = re.sub(r'\\\n', ' ', t).replace('\\"', '"'); t = re.sub(r'\s+', ' ', t)
        o = -1
        if v >= cfg['ovl']:
            sc = sect.get(f)
            if sc is None or sc not in ovl or SCENES_NOT.search(sc) or SCENES_NOT.search(f): continue
            o = ovl[sc]
        elif not MAIN_HOOK.search(t) or MAIN_NOT.search(t): continue
        if NOT_HOOK.search(t): skipped.append((f, hex(v), 'elsewhere')); continue
        for a, b in HOST_SAME.items(): t = t.replace(a, b)
        ok = True
        t = t.replace('void mp_hud_bar(', 'void mp_hud_bar_corners(')
        for m in list(re.finditer(r'(?:extern "C" )?((?:void|gpr|float|int|uint32_t|int32_t)\b)[ \*]*(\w+)\(([^()]*(?:uint8_t\*|void)[^()]*)\);', t)):
            t = t.replace(m[0], '', 1)
            if m[2] in where: continue
            if m[2] in HAVE or m[2] in HOST: protos[m[2]] = f'extern "C" {m[1]} {m[2]}({m[3]});'
            else: ok = False; skipped.append((f, hex(v), m[2]))
        if not ok: continue
        t = re.sub(r'\b(\w+)\(rdram, ', lambda m: f'patch(rdram, 0x{where[m[1]]:08X}, ' if m[1] in where else m[0], t)
        sprites, mine = ('0x800FA1B0', '0x800CDD70') if g == 'mp2' else ('0x800EE330', '0x800CDD70')
        if 'mp_hud' in t: t = re.sub(r', 0xC\b', ', 0x10', t)
        t = t.replace('mp_hud_bar(', 'mp_hud_bar_corners(') # (MP3's sprites' places are floats)
        t = t.replace(f'(gpr)(int32_t){sprites}', f'(gpr)(int32_t){mine}')
        t = re.sub(r'\(gpr\)\(int32_t\)0x(80[0-3][0-9A-F]{5})\b', lambda m: m[0] if m[1] == mine[2:] else f'HERE(0x{m[1]})', t)
        t = re.sub(r'\(gpr\)\(int32_t\)\(0x(80[0-3][0-9A-F]{5}) \+', r'(HERE(0x\1) +', t)
        t = t.replace('(gpr)(int32_t)at[i]', 'HERE(at[i])')
        if g == 'mp1' and (o, v) == (35, 0x800FC280): # Crane Game: a part's place as ultimate_vm.cpp's part_matrix has it
            t, n = re.subn(r'int32_t place = .*? gpr matrix', 'int32_t place = part_place(rdram, ctx->r21, ctx->r19); gpr matrix', t)
            assert n == 1, 'Crane Game: the hook is not as it was'
        hk.append((o, v, f, t))
    with open(f'src/src/game/vm_patches_{g}.inl', 'w', newline='\n') as w:
        w.write(f'// Made by tools/gen_vm_patches.py from engines/{g}/patches ({", ".join(cfg["files"])}) and its us.toml: not by hand.\n')
        w.write('#ifdef VM_PATCHES_OUTSIDE\n')
        for x in sorted(set(natives)): w.write(f'extern "C" void {x}(uint8_t*, recomp_context*);\n')
        for x in protos.values(): w.write(x + '\n')
        w.write('#else\n')
        w.write('static const uint32_t words[] = {\n')
        for k in range(0, len(words), 12): w.write('    ' + ', '.join(f'0x{x:X}' for x in words[k:k + 12]) + ',\n')
        w.write('};\nstatic const uint32_t pointers[] = { ' + ', '.join(map(str, pointers or [0xFFFFFFFF])) + ' };\n')
        w.write(f'static const uint32_t bss_end = 0x{bss_end:08X};\n')
        w.write('static recomp_func_t* const natives[] = { ' + ', '.join(natives) + ' };\n')
        w.write('static const Patch patches[] = { // overlay, the function, what it is now\n')
        for o, a, b, f in patches: w.write(f'    {{ {o}, 0x{a:08X}, 0x{b:08X} }}, // {f}\n')
        w.write('};\nstatic const Hook hooks[] = { // overlay, before which instruction\n')
        for t in OWN.get(g, []): w.write(t + '\n')
        for o, v, f, t in hk: w.write(f'    {{ {o}, 0x{v:08X}, [](uint8_t* rdram, recomp_context* ctx) {t if t.startswith("{") else "{ " + t + " }"} }}, // {f}\n')
        w.write('};\n')
        for x in 'widescreen_overlay scene_zoomed scene_unzoomed scene_centre scene_margin scene_split scene_split_cut scene_stacked scene_wider scene_closer'.split():
            w.write(f'static const uint32_t at_{x} = 0x{where.get(x, 0):08X};\n')
        for x in 'widescreen_model_queued widescreen_form_file widescreen_form_loaded widescreen_stage_copies_placed widescreen_slot_dark_start widescreen_slot_dark_end widescreen_scene_piece sea_filter_sprite sea_filter_sprite_drawn'.split():
            w.write(f'static const uint32_t fn_{x} = 0x{where.get(x, 0):08X};\n')
        w.write('#endif\n')
    print(g, f'{len(words) * 4:#x} bytes, variables to {bss_end:#x}, {len(natives)} natives, {len(patches)} functions, {len(hk)} hooks')
    for x in skipped: print('   without', *x)
for g in GAMES: one(g)
