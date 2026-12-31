#!/usr/bin/env python3
# source.half_store_rounded (REDS-1 item 5) - EVERY HALF-FLOAT STORE ROUNDS TO NEAREST FIRST.
#
# WHY: an rgba16f image store CONVERTS BY TRUNCATION on NVIDIA 595.x (Vulkan leaves the f32 -> f16 store's rounding to the
# implementation). Measured on gi.card_truth's lamp-lit wall: 1,086 stored texels lay in (-1.25, 0] half-float steps of
# the analytic, none above - every value half a step low (-0.024..-0.049 % by binade), a bias at the stores' own quantum
# (gi.card_truth T1, the voxel light store's series limit, the hold rule written for round-to-nearest). The helper
# jahRoundHalf (irisgl engine/src/rayquery/include/jah_half_round.glsl; the Hlms piece JahHalfRound) adds half a step
# on the float's bits so the truncating store rounds to nearest.
#
# THE LAW, two halves:
#   (1) THE RAY JOBS: every imageStore into an image declared rgba16f / rg16f / r16f in engine/src/rayquery/**/*.comp
#       (the new module's own folder, photon/, with them) carries jahRoundHalf in its stored value.
#   (2) THE HLMS COMPUTE MEDIA whose formats are bound at run time (no qualifier in the text): the stores named below -
#       the Photon voxel light store (the injection, the bounce, the directional levels), the cards' relight and the
#       upscale's two stores (UPSCALER-U1, through its macro jahDstStore) - write through jahRoundHalf or a store macro
#       that is it (jahStoreLight / jahStoreDirect, whose float branch must be jahRoundHalf), and EVERY job that writes
#       them lists the piece JahHalfRound.
# A NEGATIVE CONTROL runs first (--self-test always): a synthetic job with an unrounded half store must be refused.
import json, os, re, sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else '.'
ENGINE = os.path.join(ROOT, 'irisgl', 'engine')

def half_images(text):
    return {m.group(2) for m in re.finditer(
        r'layout\(\s*(rgba16f|rg16f|r16f)\s*,[^)]*\)\s*uniform\s+(?:\w+\s+)*image\w+\s+(\w+)', text)}

def stores(text, names, verbs=('imageStore',)):
    """(name, line, the stored value's text) for every store into one of `names` (None: every call of a store macro
    in `verbs`, whose first argument is the texel, not the image)"""
    out = []
    for m in re.finditer(r'\b(' + '|'.join(verbs) + r')\(\s*(\w+)\b', text):
        if names is not None and m.group(2) not in names:
            continue
        if text[:m.start()].rstrip().endswith('#define'):
            continue
        i = text.index('(', m.start())
        depth, commas, j = 0, [], i
        while j < len(text):
            c = text[j]
            if c in '([':
                depth += 1
            elif c in ')]':
                depth -= 1
                if depth == 0:
                    break
            elif c == ',' and depth == 1:
                commas.append(j)
            j += 1
        value = text[commas[-1] + 1:j] if commas else ''
        out.append((m.group(2), text[:m.start()].count('\n') + 1, value))
    return out

ROUNDED = re.compile(r'\b(jahRoundHalf|jahStoreLight|jahStoreDirect)\s*\(')

def check_ray_job(path, text):
    bad = []
    for name, line, value in stores(text, half_images(text)):
        if not ROUNDED.search(value):
            bad.append('%s:%d imageStore( %s, ... ) stores an unrounded value into a half-float image' % (path, line, name))
    return bad

# (2) the Hlms compute media: file -> the images it stores into whose bound format is half float
HLMS_STORES = {
    'media/Photon/Voxel/LightInjection_piece_cs.any':
        ('LightInjection_cs', {'halfStore', 'halfStoreDirect', 'dirOut0', 'dirOut1', 'dirOut2'}),
    'media/Photon/Voxel/LightVctBounceInject_piece_cs.any':
        ('LightVctBounceInject_cs', {'lightVoxel'}),
    'media/Photon/Voxel/AnisotropicMipVctStep0_piece_cs.any':
        ('AnisotropicMipVctStep0_cs', {'outLightHigherMip0', 'outLightHigherMip1', 'outLightHigherMip2'}),
    'media/Photon/Voxel/AnisotropicMipVctStep1_piece_cs.any':
        ('AnisotropicMipVctStep1_cs', {'outLightHigherMip0', 'outLightHigherMip1', 'outLightHigherMip2'}),
    'media/Hlms/Jahshaka/JahCardLight_cs.glsl':
        ('JahCardLight_cs', {'cardRadiance', 'cardGather', 'cardIndirect', 'cardFlat'}),
    # the upscale (UPSCALER-U1): its RGBA16F targets are bound at run time and written through the store macro
    # jahDstStore( texel, value ) in both of its jobs (Jahshaka/Upscale, Jahshaka/UpscaleSharpen)
    'media/Hlms/Jahshaka/JahUpscale_cs.glsl':
        ('JahUpscale_cs', None, ('jahDstStore',)),
}
MACRO_FLOAT = re.compile(r'#define\s+(jahStoreLight|jahStoreDirect)\(\s*x\s*\)\s*(.*)')

def check_hlms(path, text, jobs):
    bad = []
    entry = HLMS_STORES[path]
    names = entry[1]
    verbs = entry[2] if len(entry) > 2 else ('imageStore', 'OGRE_imageWrite3D4', 'OGRE_imageWrite3D1')
    found = stores(text, names, verbs)
    if not found:
        bad.append('%s: none of its listed half-float stores found (%s) - the guard reads stale names' %
                   (path, sorted(names) if names is not None else verbs))
    for name, line, value in found:
        if not ROUNDED.search(value):
            bad.append('%s:%d a store into %s holds an unrounded value' %
                       (path, line, name if names is not None else verbs[0] + '( ' + name + ', ... )'))
    for m in MACRO_FLOAT.finditer(text):
        body = m.group(2).strip()
        if not (body.startswith('toSRGB') or body.startswith('jahRoundHalf')):
            bad.append('%s: #define %s( x ) %s - its float branch must be jahRoundHalf( x )' % (path, m.group(1), body))
    if not jobs:
        bad.append('%s: no compute job has source %s - the guard reads a stale name' % (path, entry[0]))
    for job, pieces in jobs:
        if 'JahHalfRound_piece_all.any' not in pieces:
            bad.append('%s: its job %s does not list JahHalfRound_piece_all.any' % (path, job))
    if '@insertpiece( JahHalfRound )' not in text:
        bad.append('%s: no @insertpiece( JahHalfRound ) - jahRoundHalf is undefined there' % path)
    return bad

def job_pieces(source):
    """(job name, piece list) of EVERY compute job whose source is `source`, from the engine's material JSONs"""
    out = []
    for js in ('media/Photon/Voxel/Voxelizer.material.json', 'media/Hlms/Jahshaka/JahshakaCompute.material.json'):
        text = open(os.path.join(ENGINE, js)).read()
        for m in re.finditer(r'"([^"]+)"\s*:\s*\{[^{}]*?"source"\s*:\s*"' + re.escape(source) +
                             r'"\s*,\s*"pieces"\s*:\s*(\[[^\]]*\])', text):
            out.append((m.group(1), json.loads(m.group(2))))
    return out

def self_test():
    job = ('layout( rgba16f, set = 0, binding = 1 ) uniform writeonly image2D outImg;\n'
           'void main() { imageStore( outImg, ivec2( 0 ), vec4( 1.0 ) ); }\n')
    good = job.replace('vec4( 1.0 ) )', 'jahRoundHalf( vec4( 1.0 ) ) )')
    return len(check_ray_job('control.comp', job)) == 1 and not check_ray_job('control.comp', good)

def main():
    if not self_test():
        print('FAIL: the negative control - an unrounded half-float store in a synthetic job was not refused')
        return 1
    print('ok   the negative control: an unrounded half-float store is refused, a rounded one passes')
    bad, ray_stores = [], 0
    rq = os.path.join(ENGINE, 'src', 'rayquery')
    jobs = sorted(os.path.relpath(os.path.join(d, f), rq) for d, _, fs in os.walk(rq) for f in fs if f.endswith('.comp'))
    if not any(f.startswith('photon' + os.sep) for f in jobs):
        bad.append('engine/src/rayquery/photon: no ray job found - the guard reads a stale folder')
    for f in jobs:
        text = open(os.path.join(rq, f)).read()
        ray_stores += len(stores(text, half_images(text)))
        bad += check_ray_job('engine/src/rayquery/' + f, text)
    for path, entry in sorted(HLMS_STORES.items()):
        bad += check_hlms(path, open(os.path.join(ENGINE, path)).read(), job_pieces(entry[0]))
    for b in bad:
        print('FAIL ' + b)
    print('%s: %d half-float stores in the ray jobs, %d Hlms media files with their jobs; %d unrounded' %
          ('FAILED' if bad else 'PASSED', ray_stores, len(HLMS_STORES), len(bad)))
    return 1 if bad else 0

sys.exit(main())
