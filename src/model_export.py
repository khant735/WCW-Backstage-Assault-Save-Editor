"""Export user-supplied preview meshes and their original textures to a portable package."""
from pathlib import Path
import math
import shutil
import tempfile
from PIL import Image


def roster_model_path(folder, wrestler, costume):
    """Resolve the existing roster folder convention without guessing missing models."""
    if not 0 <= wrestler < 64 or not 0 <= costume < 4:
        raise ValueError('Invalid roster or costume index')
    root = Path(folder) / f'costu{wrestler*10+costume:03d}'
    return next((root / name for name in ('wrestler.obj', 'body.obj')
                 if (root / name).is_file()), root / 'wrestler.obj')


def export_preview_package(destination, vertices, faces, groups, uv, face_uv, materials):
    """Preserve original coordinates and UV orientation; pack original RGBA images.

    Multi-material UVs outside [0,1] cannot be packed without splitting polygons;
    reject them rather than silently corrupting the texture mapping.
    """
    if len(faces) != len(groups) or len(faces) != len(face_uv):
        raise ValueError('Inconsistent mesh arrays')
    used = list(dict.fromkeys(mat for _, mat in face_uv))
    textures = {mat: materials[mat] if mat in materials else Image.new('RGBA', (1, 1), 'white')
                for mat in used}
    if not textures:
        raise ValueError('No faces to export')
    # A single texture can retain repeat/out-of-range coordinates unchanged.
    single = len(textures) == 1
    padding = 0 if single else 1
    width = sum(im.width+2*padding for im in textures.values())
    height = max(im.height+2*padding for im in textures.values())
    if width > 16384 or height > 16384 or width*height > 32*1024*1024:
        raise ValueError('Atlas exceeds export size limit')
    atlas = Image.new('RGBA', (width, height))
    regions = {}
    x = 0
    for mat, im in textures.items():
        im = im.convert('RGBA')
        w, h = im.size
        atlas.paste(im, (x+padding, padding))
        if padding:
            # Duplicate edge texels into a guard band for bilinear sampling.
            atlas.paste(im.crop((0,0,1,h)), (x,1))
            atlas.paste(im.crop((w-1,0,w,h)), (x+w+1,1))
            atlas.paste(atlas.crop((x,1,x+w+2,2)), (x,0))
            atlas.paste(atlas.crop((x,h,x+w+2,h+1)), (x,h+1))
        regions[mat] = (x+padding, w, h)
        x += w+2*padding
    lines = ['# Original-coordinate local preview export', 'mtllib wrestler.mtl']
    lines += ['v ' + ' '.join(format(n, '.17g') for n in v) for v in vertices]
    out_faces = []
    next_uv = 1
    for face, group, (indices, mat) in zip(faces, groups, face_uv):
        if len(face) != len(indices) or any(i < 0 or i >= len(vertices) for i in face):
            raise ValueError('Invalid face indices')
        group = str(group).replace('\n', ' ').replace('\r', ' ')
        x, w, h = regions[mat]
        tokens = []
        for vertex, index in zip(face, indices):
            if mat not in materials:
                u, v = .5, .5
            elif 0 <= index < len(uv):
                u, v = uv[index]
            else:
                raise ValueError('Textured face lacks valid UV coordinates')
            if not all(math.isfinite(n) for n in (u, v)):
                raise ValueError('Invalid UV')
            if not single:
                if not (0 <= u <= 1 and 0 <= v <= 1):
                    raise ValueError('Multi-material atlas cannot preserve repeating UVs outside [0,1]')
                u, v = (x+u*w)/width, 1-(padding+(1-v)*h)/height
            lines.append(f'vt {u:.17g} {v:.17g}')
            tokens.append(f'{vertex+1}/{next_uv}')
            next_uv += 1
        out_faces.extend([f'g {group}', 'usemtl atlas', 'f '+' '.join(tokens)])
    root = Path(tempfile.mkdtemp(prefix='WCW-model-', dir=destination))
    try:
        (root/'wrestler.obj').write_text('\n'.join(lines+out_faces)+'\n', encoding='utf-8')
        (root/'wrestler.mtl').write_text('newmtl atlas\nKd 1 1 1\nmap_Kd atlas.png\n', encoding='ascii')
        atlas.save(root/'atlas.png')
    except Exception:
        shutil.rmtree(root)
        raise
    return root
