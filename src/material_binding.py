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
