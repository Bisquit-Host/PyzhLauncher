"""make.py <program_info>   writes the rendered icon in every format"""
import json,subprocess,shutil,os,sys,base64
P=sys.argv[1]+'/'; I=os.path.dirname(os.path.abspath(__file__))+'/'; run=subprocess.check_call
r=lambda o,n: run(['/tmp/pyzh-render',I+'full.png',o,str(n),'m'])
r('/tmp/logo.png',384); d=base64.b64encode(open('/tmp/logo.png','rb').read()).decode()
open(P+'org.prismlauncher.PrismLauncher.svg','w').write(f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 384 384" width="384" height="384"><image width="384" height="384" xlink:href="data:image/png;base64,{d}"/></svg>\n')
D=P+'PrismLauncher.icon/'; shutil.rmtree(D+'Assets'); os.makedirs(D+'Assets'); shutil.copy(I+'pyzh.png',D+'Assets/pyzh.png')
c=lambda h:'srgb:'+','.join('%.5f'%(int(h[i:i+2],16)/255) for i in(1,3,5))+',1.00000'
fill=lambda a,b:{"linear-gradient":[c(a),c(b)],"orientation":{"start":{"x":.3,"y":0},"stop":{"x":.7,"y":1}}}
json.dump({"fill-specializations":[{"value":fill('#7CC4FA','#2F6BE8')},{"appearance":"dark","value":fill('#2F66BE','#12245F')}],"groups":[{"layers":[{"glass":False,"image-name":"pyzh.png","name":"pyzh"}],"shadow":{"kind":"neutral","opacity":.35},"translucency":{"enabled":False,"value":.5}}],"supported-platforms":{"squares":["macOS"]}},open(D+'icon.json','w'),indent=2); open(D+'icon.json','a').write('\n')
T='/tmp/pyzh.iconset'; shutil.rmtree(T,1); os.makedirs(T)
for s in (16,32,128,256,512): r(f'{T}/icon_{s}x{s}.png',s); r(f'{T}/icon_{s}x{s}@2x.png',2*s)
run(['iconutil','-c','icns',T,'-o',P+'prismlauncher.icns']); r(P+'org.prismlauncher.PrismLauncher_256.png',256)
S=(256,128,64,48,32,24,16)
for s in S: r(f'/tmp/ico{s}.png',s)
run(['magick']+[f'/tmp/ico{s}.png' for s in S]+[P+'prismlauncher.ico'])
