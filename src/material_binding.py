"""Generic, explicit texture placement on a user-defined UV atlas."""
from PIL import Image


class MaterialAtlas:
    def __init__(self, width=256, height=256):
        self.image = Image.new('RGBA', (width, height))
        self.regions = []

    def place(self, image, x, y, label):
        w, h = image.size
        if x < 0 or y < 0 or x+w > self.image.width or y+h > self.image.height:
            raise ValueError('Texture placement falls outside the atlas')
        if any(x < r+rw and r < x+w and y < t+rh and t < y+h
               for r,t,rw,rh,_ in self.regions):
            raise ValueError('Texture placement overlaps an existing region')
        self.image.paste(image.convert('RGBA'), (x,y))
        self.regions.append((x,y,w,h,label))

    def clear(self):
        self.image.paste((0,0,0,0), (0,0,*self.image.size))
        self.regions.clear()


def binding_profile(geometry, textures, atlas):
    """Serialize placement metadata only, never original game asset bytes."""
    from hashlib import sha256
    by_path = {r.path:r for r in textures}
    if not atlas.regions:
        raise ValueError('No texture regions to save')
    return {'version':1, 'geometry':geometry.path,
            'geometry_sha256':sha256(geometry.data).hexdigest(),
            'placements':[{'path':label,'sha256':sha256(by_path[label].data).hexdigest(),
                           'x':x,'y':y,'width':w,'height':h}
                          for x,y,w,h,label in atlas.regions]}


def restore_profile(profile, geometry, textures, decode, *, decode_resource=None):
    """Resolve exact local records and validate all placements before returning."""
    from hashlib import sha256
    if not isinstance(profile,dict) or profile.get('version') != 1:
        raise ValueError('Unsupported binding profile version')
    def resolve(records, path, digest):
        matches=[r for r in records if r.path==path]
        if len(matches)!=1 or sha256(matches[0].data).hexdigest()!=digest:
            raise ValueError(f'Missing, ambiguous or changed resource: {path}')
        return matches[0]
    model=resolve(geometry,profile.get('geometry'),profile.get('geometry_sha256'))
    placements=profile.get('placements')
    if not isinstance(placements,list) or not 1<=len(placements)<=4096:
        raise ValueError('Invalid placement list')
    atlas=MaterialAtlas()
    for p in placements:
        if not isinstance(p,dict) or any(type(p.get(k)) is not int for k in ('x','y','width','height')):
            raise ValueError('Invalid placement coordinates')
        r=resolve(textures,p.get('path'),p.get('sha256'))
        im=decode_resource(r) if decode_resource is not None else decode(r.data)
        if im.size!=(p['width'],p['height']):
            raise ValueError('Texture dimensions changed')
        atlas.place(im,p['x'],p['y'],r.path)
    return model,atlas
