import bpy, bmesh, math, sys
from mathutils import Vector, Matrix, Euler
a=sys.argv[sys.argv.index('--')+1:]; OUT=a[0]; RES=int(a[1]); SPP=int(a[2])
bpy.ops.wm.read_factory_settings(use_empty=True); S=bpy.context.scene; C=S.collection
def lin(h): 
    c=[int(h[i:i+2],16)/255 for i in(1,3,5)]; return tuple(x/12.92 if x<.04045 else((x+.055)/1.055)**2.4 for x in c)+(1,)
def mat(n,col,rough=.5,sss=0,coat=0,sheen=0,sr=(1,.6,.5),emit=0):
    m=bpy.data.materials.new(n); m.use_nodes=True; b=next(x for x in m.node_tree.nodes if x.type=='BSDF_PRINCIPLED'); I=b.inputs
    I['Base Color'].default_value=lin(col); I['Roughness'].default_value=rough
    if sss: I['Subsurface Weight'].default_value=sss; I['Subsurface Radius'].default_value=sr; I['Subsurface Scale'].default_value=.12
    if coat: I['Coat Weight'].default_value=coat; I['Coat Roughness'].default_value=.04
    if sheen: I['Sheen Weight'].default_value=sheen; I['Sheen Roughness'].default_value=.4
    if emit: I['Emission Color'].default_value=lin(col); I['Emission Strength'].default_value=emit
    return m
FUR=mat('fur','#F1F2FB',.55,.35,0,.35,(.5,.6,1)); INK=mat('ink','#17122A',.30,0,.45); HAIR=mat('hair','#1D1733',.6); MOUTH=mat('mouth','#6E1F3A',.5,.2); TONGUE=mat('tongue','#FF7F93',.35,.3,.3)
def obj(me,n,m,parent=None):
    o=bpy.data.objects.new(n,me); C.objects.link(o); me.materials.append(m)
    for p in me.polygons: p.use_smooth=True
    if parent: o.parent=parent
    return o
def ball(bm,c,s,rot=(0,0,0)): bmesh.ops.create_uvsphere(bm,u_segments=64,v_segments=40,radius=1,matrix=Matrix.Translation(c)@Euler(rot).to_matrix().to_4x4()@Matrix.Diagonal((*s,1)))
def blob(n,parts,m,parent=None,voxel=.025,smooth=12):
    me=bpy.data.meshes.new(n); bm=bmesh.new()
    for q in parts: ball(bm,*q)
    bm.to_mesh(me); o=obj(me,n,m,parent); r=o.modifiers.new('r','REMESH'); r.mode='VOXEL'; r.voxel_size=voxel; r.use_smooth_shade=True
    s=o.modifiers.new('s','SMOOTH'); s.factor=.5; s.iterations=smooth; return o
def one(n,c,s,m,parent=None,rot=(0,0,0)):
    me=bpy.data.meshes.new(n); bm=bmesh.new(); ball(bm,c,s,rot); bm.to_mesh(me); return obj(me,n,m,parent)
def tube(n,pts,r,m,parent=None,taper=True):
    cu=bpy.data.curves.new(n,'CURVE'); cu.dimensions='3D'; cu.bevel_depth=r; cu.bevel_resolution=8; cu.use_fill_caps=True; cu.resolution_u=24
    sp=cu.splines.new('BEZIER'); sp.bezier_points.add(len(pts)-1)
    for i,(b,p) in enumerate(zip(sp.bezier_points,pts)): b.co=p; b.handle_left_type=b.handle_right_type='AUTO'; b.radius=(1-.8*i/(len(pts)-1)) if taper else 1
    o=bpy.data.objects.new(n,cu); C.objects.link(o); cu.materials.append(m)
    if parent: o.parent=parent
    return o
head=bpy.data.objects.new('head',None); C.objects.link(head)
# --- head: a big round dome, full cheeks and the two puffs of the muzzle
H=blob('skull',[((0,.02,.02),(1.12,1.04,1.10)),((0,0,-.14),(1.17,1.06,.96)),((-.30,-.16,-.30),(.86,.84,.70)),((.30,-.16,-.30),(.86,.84,.70)),((-.20,-.98,-.33),(.29,.27,.21)),((.20,-.98,-.33),(.29,.27,.21)),((0,-.86,-.56),(.33,.28,.22))],FUR,head,.02,16)
H.data.materials.append(MOUTH)
bpy.context.view_layer.update(); dg=bpy.context.evaluated_depsgraph_get(); He=H.evaluated_get(dg)
PLAIN=bpy.data.meshes.new_from_object(He)
PO=bpy.data.objects.new('plain',PLAIN); C.objects.link(PO); PO.hide_render=True; bpy.context.view_layer.update()
def on(x,z,lift=0):
    ok,p,n,_=PO.ray_cast(Vector((x,-4,z)),Vector((0,1,0))); return p+n*lift,n
# --- eyes
def eyemat(look):
    m=bpy.data.materials.new('eye'); m.use_nodes=True; t=m.node_tree; b=next(x for x in t.nodes if x.type=='BSDF_PRINCIPLED')
    co=t.nodes.new('ShaderNodeTexCoord'); nz=t.nodes.new('ShaderNodeVectorMath'); nz.operation='NORMALIZE'; dt=t.nodes.new('ShaderNodeVectorMath'); dt.operation='DOT_PRODUCT'; dt.inputs[1].default_value=Vector(look).normalized()
    ac=t.nodes.new('ShaderNodeMath'); ac.operation='ARCCOSINE'; r=t.nodes.new('ShaderNodeValToRGB'); e=r.color_ramp.elements
    for pos,c in ((0,'#080612'),(.41,'#080612'),(.46,'#1B55B8'),(.62,'#6BD3FA'),(.66,'#14306A'),(.70,'#FFFFFF')):
        x=e.new(pos); x.color=lin(c)
    e.remove(e[0]); e.remove(e[-1]) if e[-1].position==1 else None
    L=t.links.new; L(co.outputs['Object'],nz.inputs[0]); L(nz.outputs[0],dt.inputs[0]); L(dt.outputs['Value'],ac.inputs[0]); L(ac.outputs[0],r.inputs[0]); L(r.outputs[0],b.inputs['Base Color'])
    b.inputs['Roughness'].default_value=.12; b.inputs['Coat Weight'].default_value=1; b.inputs['Coat Roughness'].default_value=.02
    return m
LID=mat('lid','#E3E4F5',.5,.3,0,.3,(.5,.6,1)); HI=mat('hi','#FFFFFF',.3,emit=5)
for s in(-1,1):
    c=Vector((s*.405,-.70,.13)); R=(.385,.36,.43)
    me=bpy.data.meshes.new('eye'); bm=bmesh.new(); ball(bm,(0,0,0),(1,1,1)); bm.to_mesh(me); e=obj(me,'eye',eyemat((.16-.05*s,-1,-.02)),head); e.location=c; e.scale=R
    # upper lid: part of a slightly larger shell
    me=bpy.data.meshes.new('lid'); bm=bmesh.new(); ball(bm,(0,0,0),(1.03,1.03,1.03)); nrm=Vector((.16*s,-.62,.0))+Vector((0,0,1)); nrm.normalize()
    bmesh.ops.bisect_plane(bm,geom=bm.verts[:]+bm.edges[:]+bm.faces[:],plane_co=Vector((0,-1,.60)),plane_no=Vector((-.16*s,.10,1)),clear_inner=True); bm.to_mesh(me)
    l=obj(me,'lid',LID,head); l.location=c; l.scale=R; so=l.modifiers.new('so','SOLIDIFY'); so.thickness=.03; so.offset=1; bv=l.modifiers.new('b','BEVEL'); bv.width=.03; bv.segments=4; bv.limit_method='ANGLE'
    one('hi',c+Vector((.14,-.335,.13)),(.056,.025,.062),HI,head,(0,0,.1)); one('hi2',c+Vector((-.05,-.345,-.14)),(.024,.018,.026),HI,head)
    P=[on(s*x,z,.045)[0] for x,z in ((.22,.70),(.30,.755),(.39,.775),(.49,.745))]; tube('brow',P,.034,HAIR,head,False); [one('bc',q,(.034,)*3,HAIR,head) for q in (P[0],P[-1])]
    for dx,dz in((-.10,.02),(.02,-.07),(.12,.03)):
        p,n=on(s*.25+dx*s*.9,-.34+dz*.9,.012); q=one('dot',(0,0,0),(.024,.024,.010),INK,head); q.location=p; q.rotation_euler=n.to_track_quat('Z','Y').to_euler()
    for k,(z,dz) in enumerate(((-.26,.10),(-.36,.0),(-.46,-.10))):
        p,_=on(s*.40,z,-.02); tube('wh',[p,p+Vector((s*.26,-.09,dz*.7+.04)),p+Vector((s*.52,.03,dz*1.5))],.011,HAIR,head)
blob('nose',[((-.06,-1.225,-.155),(.115,.085,.068)),((.06,-1.225,-.155),(.115,.085,.068)),((0,-1.22,-.19),(.10,.085,.085)),((0,-1.205,-.235),(.06,.07,.06))],INK,head,.012,22)
def smile(n,c,sz,m,top,bend):
    me=bpy.data.meshes.new(n); bm=bmesh.new(); ball(bm,(0,0,0),sz)
    bmesh.ops.bisect_plane(bm,geom=bm.verts[:]+bm.edges[:]+bm.faces[:],plane_co=(0,0,top),plane_no=(0,0,1),clear_outer=True); bmesh.ops.holes_fill(bm,edges=[e for e in bm.edges if e.is_boundary])
    bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>4])
    for v in bm.verts: v.co.z+=bend*v.co.x**2
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bm.to_mesh(me); o=obj(me,n,m,head); o.location=c; return o
mo,_=on(0,-.60); cut=smile('cut',(0,mo.y+.02,-.545),(.215,.26,.19),MOUTH,.02,1.3); cut.hide_render=True; cut.display_type='WIRE'
b=H.modifiers.new('b','BOOLEAN'); b.object=cut; b.operation='DIFFERENCE'; b.solver='EXACT'; b.material_mode='TRANSFER'
one('tongue',(0,mo.y+.19,-.675),(.13,.17,.075),TONGUE,head)
head.rotation_euler=(math.radians(5),math.radians(-9),math.radians(-20))
# --- body
B=blob('body',[((.03,.12,-1.05),(.98,.9,.8)),((.08,.2,-1.75),(1.42,1.1,.85)),((.15,.3,-2.5),(1.95,1.3,1.1))],FUR,None,.04,24)
# --- scarf
def scarfmat(nu,nv):
    m=bpy.data.materials.new('scarf'); m.use_nodes=True; t=m.node_tree; b=next(x for x in t.nodes if x.type=='BSDF_PRINCIPLED'); N=t.nodes.new; L=t.links.new
    uv=N('ShaderNodeTexCoord'); sx=N('ShaderNodeSeparateXYZ'); L(uv.outputs['UV'],sx.inputs[0])
    def stripe(o,n,w):
        x=N('ShaderNodeMath'); x.operation='MULTIPLY'; x.inputs[1].default_value=n; L(o,x.inputs[0]); f=N('ShaderNodeMath'); f.operation='FRACT'; L(x.outputs[0],f.inputs[0]); g=N('ShaderNodeMath'); g.operation='LESS_THAN'; g.inputs[1].default_value=w; L(f.outputs[0],g.inputs[0]); return g.outputs[0]
    u,v=stripe(sx.outputs[0],nu,.46),stripe(sx.outputs[1],nv,.46); ad=N('ShaderNodeMath'); ad.operation='ADD'; L(u,ad.inputs[0]); L(v,ad.inputs[1]); d=N('ShaderNodeMath'); d.operation='DIVIDE'; d.inputs[1].default_value=2; L(ad.outputs[0],d.inputs[0])
    r=N('ShaderNodeValToRGB'); r.color_ramp.interpolation='CONSTANT'; e=r.color_ramp.elements; e[0].color=lin('#FFE07A'); e[1].position=.4; e[1].color=lin('#FFC24A'); x=e.new(.9); x.color=lin('#8E86F2'); L(d.outputs[0],r.inputs[0]); L(r.outputs[0],b.inputs['Base Color'])
    w=N('ShaderNodeTexWave'); w.wave_type='BANDS'; w.bands_direction='DIAGONAL'; mp=N('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(nu*2.6,nv*2.6,1); L(uv.outputs['UV'],mp.inputs[0]); L(mp.outputs[0],w.inputs[0]); bu=N('ShaderNodeBump'); bu.inputs['Strength'].default_value=.22; bu.inputs['Distance'].default_value=.02; L(w.outputs['Fac'],bu.inputs['Height']); L(bu.outputs[0],b.inputs['Normal'])
    b.inputs['Roughness'].default_value=.9; b.inputs['Sheen Weight'].default_value=.3; return m
def ring(z,R,r,sc,rot,sm):
    me=bpy.data.meshes.new('ring'); nu,nv=160,40; V=[];F=[];uvs=[]
    for i in range(nu):
        A=2*math.pi*i/nu; wob=1+.03*math.sin(3*A+z*5)
        for j in range(nv):
            B=2*math.pi*j/nv; sq=lambda x:math.copysign(abs(x)**.8,x); f=1+.10*math.sin(2*B+5*A+z*9)+.06*math.sin(3*B-7*A+z*4); q=(R+r*.72*f*sq(math.cos(B)))*wob; V.append((q*math.cos(A),q*math.sin(A)*.94,r*1.2*f*sq(math.sin(B))+.05*math.sin(2*A+z*7)))
    for i in range(nu):
        for j in range(nv): F.append((i*nv+j,((i+1)%nu)*nv+j,((i+1)%nu)*nv+(j+1)%nv,i*nv+(j+1)%nv)); uvs+=[(i/nu,j/nv),((i+1)/nu,j/nv),((i+1)/nu,(j+1)/nv),(i/nu,(j+1)/nv)]
    me.from_pydata(V,[],F); l=me.uv_layers.new(); [setattr(l.data[k],'uv',q) for k,q in enumerate(uvs)]
    o=obj(me,'ring',sm); o.location=(0,.03,z); o.rotation_euler=rot; return o
SM=scarfmat(17,5); ring(-.90,.86,.20,1,(math.radians(7),math.radians(-9),0),SM); ring(-1.17,.95,.23,1,(math.radians(-3),math.radians(4),.5),SM)
# the end of it, blown to the side
me=bpy.data.meshes.new('tail'); nu,nv=60,14; V=[];F=[];uvs=[]
for i in range(nu+1):
    u=i/nu; x=.62+1.9*u; y=-.72-.16*math.sin(u*5.2)+.35*u; z=-1.10+.34*u+.15*math.sin(u*6.0); w=.20+.13*u
    for j in range(nv+1): v=j/nv-.5; V.append((x-.12*v,y+.10*math.sin(u*7+v*3)*u,z+2*w*v))
for i in range(nu):
    for j in range(nv): F.append((i*(nv+1)+j,(i+1)*(nv+1)+j,(i+1)*(nv+1)+j+1,i*(nv+1)+j+1)); uvs+=[(i/nu,j/nv),((i+1)/nu,j/nv),((i+1)/nu,(j+1)/nv),(i/nu,(j+1)/nv)]
me.from_pydata(V,[],F); l=me.uv_layers.new(); [setattr(l.data[k],'uv',q) for k,q in enumerate(uvs)]
t=obj(me,'tail',scarfmat(7,3)); so=t.modifiers.new('s','SOLIDIFY'); so.thickness=.07; so.offset=0; bv=t.modifiers.new('b','BEVEL'); bv.width=.045; bv.segments=4; bv.limit_method='ANGLE'
# --- fur
bpy.context.view_layer.update()
def furmat():
    m=bpy.data.materials.new('hairs'); m.use_nodes=True; t=m.node_tree; out=next(n for n in t.nodes if n.type=='OUTPUT_MATERIAL'); h=t.nodes.new('ShaderNodeBsdfHairPrincipled'); h.parametrization='COLOR'; h.inputs['Color'].default_value=(.80,.83,.93,1); h.inputs['Roughness'].default_value=.45; h.inputs['Radial Roughness'].default_value=.6; t.links.new(h.outputs[0],out.inputs[0]); return m
def fur(o,count,length,weight,kids):
    dg=bpy.context.evaluated_depsgraph_get(); me=bpy.data.meshes.new_from_object(o.evaluated_get(dg)); o.modifiers.clear(); o.data=me; me.materials.append(furmat())
    g=o.vertex_groups.new(name='len'); d=o.vertex_groups.new(name='den'); inner={v for p in me.polygons if p.material_index==1 for v in p.vertices}
    for v in me.vertices:
        w=0 if v.index in inner else weight(v.co); g.add([v.index],max(w,.02),'REPLACE'); d.add([v.index],0 if w<=.03 else 1,'REPLACE')
    p=o.modifiers.new('fur','PARTICLE_SYSTEM').particle_system; q=p.settings; q.type='HAIR'; q.count=count; q.hair_length=length; q.hair_step=4; q.display_step=4; q.render_step=4; q.emit_from='FACE'; q.use_modifier_stack=False; q.use_advanced_hair=True
    q.child_type='INTERPOLATED'; q.rendered_child_count=kids; q.child_length=1; q.roughness_1=.010; q.roughness_endpoint=.045; q.clump_factor=.08; q.root_radius=.5; q.tip_radius=.05; q.radius_scale=.011; q.material=len(me.materials)
    q.normal_factor=.010; q.object_align_factor=(0,.012,-.020); q.brownian_factor=.006; p.vertex_group_length='len'; p.vertex_group_density='den'
EY=[Vector((k*.405,-.70,.13)) for k in(-1,1)]
def face(c):
    w=1
    for e in EY: dd=Vector(((c.x-e.x)/.385,(c.y-e.y)/.36,(c.z-e.z)/.43)).length; w=min(w,max(0,(dd-1.02)/.5))
    w=min(w,.12+max(0,(Vector((c.x,(c.y+1.2)*.8,(c.z+.38)*1.1)).length-.34)/.7))
    return max(w,0)
fur(H,22000,.19,face,30); fur(B,16000,.24,lambda c:1,30)
# --- light
def area(loc,size,power,col,target=(0,0,-.2)):
    l=bpy.data.lights.new('a','AREA'); l.energy=power; l.size=size; l.color=lin(col)[:3]; o=bpy.data.objects.new('a',l); C.objects.link(o); o.location=loc; o.rotation_euler=(Vector(target)-Vector(loc)).to_track_quat('-Z','Y').to_euler()
area((-3.2,-4.2,4.6),1.9,400,'#FFEFD8'); area((3.8,2.4,2.2),3.0,430,'#7CCBFF'); area((-3.6,2.2,.6),2,210,'#FF9ADB'); area((2.5,-5,-1.5),4,45,'#FFE3CC')
W=bpy.data.worlds.new('w'); S.world=W; W.use_nodes=True; bg=next(n for n in W.node_tree.nodes if n.type=='BACKGROUND'); bg.inputs[0].default_value=lin('#A9BEFF'); bg.inputs[1].default_value=.5
cam=bpy.data.cameras.new('c'); cam.lens=121; co=bpy.data.objects.new('c',cam); C.objects.link(co); co.location=(.06,-10.6,.25); co.rotation_euler=(Vector((.10,0,-.27))-co.location).to_track_quat('-Z','Y').to_euler(); S.camera=co
S.render.engine='CYCLES'; S.cycles.samples=SPP; S.cycles.use_denoising=True
try:
    pr=bpy.context.preferences.addons['cycles'].preferences; pr.compute_device_type='METAL'; pr.get_devices(); [setattr(d,'use',True) for d in pr.devices]; S.cycles.device='GPU'
except Exception as e: print('CPU',e)
S.render.film_transparent=True; S.render.resolution_x=S.render.resolution_y=RES; S.render.image_settings.file_format='PNG'; S.render.image_settings.color_mode='RGBA'; S.view_settings.view_transform='Standard'
S.render.filepath=OUT; bpy.ops.render.render(write_still=True)
