"""Our own text labels, drawn once and kept as images: the same pixels on every PC, whatever fonts Windows has."""
import os
from PIL import Image
def img(n): return Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'art',n+'.png')).convert('RGBA')
