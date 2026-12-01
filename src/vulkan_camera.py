"""Camera matching the software viewer's orthographic projection."""
import math

def camera_matrix(vertices, yaw, pitch, zoom, pan_x, pan_y, roll, flip_y, width, height):
    if width<=0 or height<=0 or not vertices:
        raise ValueError('Invalid viewport or geometry')
    c,s=math.cos(yaw),math.sin(yaw)
    d,e=math.cos(pitch),math.sin(pitch)
    cr,sr=math.cos(math.radians(roll)),math.sin(math.radians(roll))
    fy=-1 if flip_y else 1
    def rotate(x,y,z):
        y*=fy
        x,z=x*c+z*s,-x*s+z*c
        y,z=y*d-z*e,y*e+z*d
        return x*cr-y*sr,x*sr+y*cr,z
    depths=[rotate(*v)[2] for v in vertices]
    lo,hi=min(depths),max(depths)
    span=max(hi-lo,1e-6)
    scale=min(width,height)*.85*zoom
    columns=[]
    for axis in ((1,0,0),(0,1,0),(0,0,1)):
        x,y,z=rotate(*axis)
        columns.extend((2*x*scale/width,-2*y*scale/height,-.98*z/span,0))
    columns.extend((2*pan_x/width,2*pan_y/height,.01+.98*hi/span,1))
    return tuple(columns)
