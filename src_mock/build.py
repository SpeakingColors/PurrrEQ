#!/usr/bin/env python3
"""Puts the mockup together: python3 src_mock/build.py SOFTERPAWS_MOCKUP.html (shared look, test sounds, dialogs) -> docs/mockup/index.html"""
import re,sys,os
h=os.path.dirname(os.path.abspath(__file__));sp=open(sys.argv[1]).read();rd=lambda n:open(os.path.join(h,n)).read()
def cut(a,b,inc=False):
    i=sp.index(a);j=sp.index(b,i);return sp[i:j+(len(b) if inc else 0)]
css=cut('<style>','</style>',True).replace('</style>',rd('extra.css')+'</style>')
hd=cut('  <div class="hd n"','  <div class="cheek l"');pr=cut('     <button class="btn" id="pprev"','    </div>\n    <div class="sp">')
logo=open(os.path.join(h,'../packaging/icon/purrreq.svg')).read().replace('width="512" height="512"','width="40" height="40" aria-label="cat head"')
body=rd('body.html').replace('@@HANDLES@@',hd).replace('@@LOGO@@',logo).replace('@@PRESETS@@',pr)
gen=rd('loops.js');wood=cut('const WALNUT_L','function buildChoices');tips=cut('/* ---------- tooltips',"$('#pname').onchange");pj=cut('const allKeys','$(\'#pexp\')').replace('Factory presets cannot','Factory presets cannot')
win=cut('/* ---------- window size','/* ---------- start').replace('DH=696','DH=730').replace('DW=1300','DW=1450')
js=rd('ui.js')
for k,v in dict(GEN=gen,WOOD=wood,TIPS=tips,PRESETJS=pj,WINDOW=win).items(): js=js.replace('@@'+k+'@@',v)
out='<!DOCTYPE html>\n<html lang="en" data-look="b"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">\n<title>PurrrEQ mockup</title>\n'+css+'</head>\n<body>\n'+body+'<script>\n'+rd('linear.js')+rd('engine.js')+'</script>\n<script>\n'+js+'</script>\n</body></html>\n'
os.makedirs(os.path.join(h,'../docs/mockup'),exist_ok=True);open(os.path.join(h,'../docs/mockup/index.html'),'w').write(out);print(len(out))
