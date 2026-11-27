from PIL import Image, ImageDraw
import os, sys
d = "Interior/Textures"; names = ["Wood","Planks","Marble","Tile","Carpet","Tatami","Fabric","Plaster","Geo"]
S = 300
sheet = Image.new("RGB", (S*3, (S+20)*3), "white")
dr = ImageDraw.Draw(sheet)
for i, n in enumerate(names):
    im = Image.open(os.path.join(d, "T_Int_%s.png" % n)).convert("RGB").resize((S//2, S//2))
    t = Image.new("RGB", (S, S))
    for x in (0, S//2):
        for y in (0, S//2):
            t.paste(im, (x, y))
    cx, cy = (i % 3) * S, (i // 3) * (S + 20)
    sheet.paste(t, (cx, cy + 20)); dr.text((cx + 5, cy + 4), n, fill="black")
sheet.save("Previews/interior_textures.png")
