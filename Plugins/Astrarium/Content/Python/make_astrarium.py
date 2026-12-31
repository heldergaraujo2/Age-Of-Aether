"""Rodar no editor com o plugin do Astrário habilitado. Somente cria os recursos ausentes."""
import json
from pathlib import Path
import unreal as ue
ROOT=Path(__file__).resolve().parents[2]/'Resources'
DEST='/Astrarium/Generated'
EL=ue.EditorAssetLibrary
ML=ue.MaterialEditingLibrary
Tools=ue.AssetToolsHelpers.get_asset_tools()
MP=ue.MaterialProperty
def fetch(path):
    return EL.load_asset(path) if EL.does_asset_exist(path) else None
def active_texture(src):
    dest=DEST+'/'+src.stem
    tx=fetch(dest)
    if tx is not None:
        return tx
    task=ue.AssetImportTask()
    for key,val in dict(automated=True,replace_existing=False,save=True,filename=str(src),destination_path=DEST,destination_name=src.stem).items():
        task.set_editor_property(key,val)
    Tools.import_asset_tasks([task])
    tx=fetch(dest)
    if not tx: raise RuntimeError('Falhou ao importar '+src.name)
    tx.set_editor_property('srgb',True)
    if src.stem.startswith(('UI_','T_Flame')):
        tx.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_EDITOR_ICON)
        tx.set_editor_property('mip_gen_settings',ue.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tx.set_editor_property('never_stream',True)
    EL.save_loaded_asset(tx,False)
    return tx
def author(m,tex):
    key='M_'+m['name']
    if fetch(DEST+'/'+key): return
    mat=Tools.create_asset(key,DEST,ue.Material,ue.MaterialFactoryNew())
    if not mat: raise RuntimeError(key)
    try:
        mat.set_editor_property('two_sided',True)
        if m['unlit']:
            mat.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
        def make(typ,x,y,**opts):
            e=ML.create_material_expression(mat,getattr(ue,'MaterialExpression'+typ),x,y)
            for k,v in opts.items():e.set_editor_property(k,v)
            return e
        def con(a,b,p,q=''):
            if ML.connect_material_expressions(a,q,b,p):return
            if p=='UVs' and ML.connect_material_expressions(a,q,b,''):return
            raise RuntimeError(('conexao',key,p,q))
        def prop(a,p,channel=''):
            if not ML.connect_material_property(a,channel,p):raise RuntimeError(('saida',key,str(p)))
        if m['name'] in ('Hearth','Ember'):
            # Animated 8x8 atlas. The source is an opacity mask. Convert density to emission.
            mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_ADDITIVE)
            uv=make('TextureCoordinate',-2180,-325)
            scaled=make('Multiply',-1930,-333,const_b=.978/8.)
            con(uv,scaled,'A')
            offset=make('AppendVector',-1870,0)
            for idx,n in enumerate(('TileX','TileY')):
                unit=make('ScalarParameter',-2210,idx*180,parameter_name=n,default_value=.011/8.)
                con(unit,offset,'AB'[idx])
            atlas=make('Add',-1580,-272)
            con(scaled,atlas,'A')
            con(offset,atlas,'B')
            spr=make('TextureSample',-1360,-240,texture=tex[m['texture']])
            con(atlas,spr,'UVs')
            power=make('Multiply',-960,0)
            con(spr,power,'A','A')
            con(spr,power,'B','A')
            red=make('VectorParameter',-934,-480,parameter_name='Edge',default_value=ue.LinearColor(2.2,.13,.008,1.))
            yellow=make('VectorParameter',-934,-260,parameter_name='Core',default_value=ue.LinearColor(4.,2.45,.43,1.))
            hot=make('Multiply',-647,-140)
            con(yellow,hot,'A')
            con(power,hot,'B')
            comb=make('Add',-409,-128)
            con(red,comb,'A')
            con(hot,comb,'B')
            prop(comb,MP.MP_EMISSIVE_COLOR)
            prop(spr,MP.MP_OPACITY,'A')
            ML.recompile_material(mat)
            if not EL.save_loaded_asset(mat,False):raise RuntimeError(key)
            return
        color=make('VectorParameter',-1090,-50,parameter_name='Tint',default_value=ue.LinearColor(*[float(v**2.2) for v in m['color']],1.0))
        root=color
        if m['texture']:
            t=make('TextureSample',-2220 if m['name'] in ('Armor','Wing') else -1120,-430,texture=tex[m['texture']])
            pigment=t
            if m['name'] in ('Armor','Wing'):
                # Rotate the three linear colour channels without duplicating textures.
                cols=[]
                for idx,key in enumerate('RGB'):
                    vec=[0.,0.,0.,1.]
                    vec[idx]=1.
                    coeff=make('VectorParameter',-1930,-650+idx*240,parameter_name='Mix'+key,default_value=ue.LinearColor(*vec))
                    ch=make('Multiply',-1640,-650+idx*220)
                    con(t,ch,'A',key)
                    con(coeff,ch,'B')
                    cols.append(ch)
                rg=make('Add',-1430,-550)
                con(cols[0],rg,'A')
                con(cols[1],rg,'B')
                mix=make('Add',-1210,-415)
                con(rg,mix,'A')
                con(cols[2],mix,'B')
                pigment=make('Saturate',-999,-400)
                con(mix,pigment,'')
            root=make('Multiply',-735,-210)
            con(pigment,root,'A')
            con(color,root,'B')
        if not m['unlit']:
            prop(root,MP.MP_BASE_COLOR)
            prop(make('Constant',-425,76,r=float(m['metal'])),MP.MP_METALLIC)
            prop(make('Constant',-425,178,r=float(m['rough'])),MP.MP_ROUGHNESS)
        ems=make('ScalarParameter',-719,370,parameter_name='Radiance',default_value=float(m['em']+.047 if not m['unlit'] else 1.04))
        out=make('Multiply',-401,356)
        con(root,out,'A')
        con(ems,out,'B')
        prop(out,MP.MP_EMISSIVE_COLOR)
        ML.recompile_material(mat)
        if not EL.save_loaded_asset(mat,False):raise RuntimeError('Falhou ao salvar '+key)
    except Exception:
        ue.log_error('Material incompleto em '+DEST+'/'+key+'. Corrija a causa antes de refazer a importacao.')
        raise
def author_matte():
    """Variante fosca da Vigilia (Edicao fosca): Metal=0, Especular=0, Aspereza=1.
    M_VigiliaFosca (opaca) cobre as superficies solidas do lobby; M_VigiliaFosca_Masked
    preserva recortes (asas/cabelo) usando o alfa de 'Cor' como mascara."""
    for name,masked in (('M_VigiliaFosca',False),('M_VigiliaFosca_Masked',True)):
        if fetch(DEST+'/'+name):
            continue
        default = EL.load_asset('/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture')
        if default is None:
            default = EL.load_asset('/Engine/EngineResources/DefaultTexture.DefaultTexture')
        if default is None:
            raise RuntimeError('Textura branca do motor indisponivel')
        mat=Tools.create_asset(name,DEST,ue.Material,ue.MaterialFactoryNew())
        if not mat: raise RuntimeError(name)
        try:
            mat.set_editor_property('two_sided',True)
            if masked:
                mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_MASKED)
            for flag in ('used_with_skeletal_mesh','used_with_static_mesh','used_with_procedural_mesh','used_with_instanced_static_meshes'):
                try: mat.set_editor_property(flag,True)
                except Exception: pass
            def make(typ,x,y,**opts):
                e=ML.create_material_expression(mat,getattr(ue,'MaterialExpression'+typ),x,y)
                for k,v in opts.items():e.set_editor_property(k,v)
                return e
            cor=make('TextureSampleParameter2D',-770,-320,parameter_name='Cor',texture=default)
            tint=make('VectorParameter',-770,-20,parameter_name='Tinta',default_value=ue.LinearColor(1.,1.,1.,1.))
            base=make('Multiply',-420,-200)
            if not ML.connect_material_expressions(cor,'',base,'A') or not ML.connect_material_expressions(tint,'',base,'B'):
                raise RuntimeError('Falha na ligacao Cor x Tinta de '+name)
            if not ML.connect_material_property(base,'',MP.MP_BASE_COLOR): raise RuntimeError('BaseColor '+name)
            metal=make('ScalarParameter',-460,120,parameter_name='Metal',default_value=0.0)
            rough=make('ScalarParameter',-460,230,parameter_name='Aspereza',default_value=1.0)
            spec=make('ScalarParameter',-460,340,parameter_name='Especular',default_value=0.0)
            if not ML.connect_material_property(metal,'',MP.MP_METALLIC): raise RuntimeError('Metal '+name)
            if not ML.connect_material_property(rough,'',MP.MP_ROUGHNESS): raise RuntimeError('Aspereza '+name)
            if not ML.connect_material_property(spec,'',MP.MP_SPECULAR): raise RuntimeError('Especular '+name)
            if masked:
                if not ML.connect_material_property(cor,'A',MP.MP_OPACITY_MASK): raise RuntimeError('OpacityMask '+name)
            ML.layout_material_expressions(mat)
            ML.recompile_material(mat)
            if not EL.save_loaded_asset(mat,False): raise RuntimeError('Falha ao salvar '+name)
            ue.log('Vigilia fosca | material pronto '+DEST+'/'+name)
        except Exception:
            ue.log_error('Material fosco incompleto em '+DEST+'/'+name+'. Corrija a causa antes de refazer.')
            raise
def author_cena():
    """Materiais da cena Vigilia das Cinzas portada do ZIP SelectChar-Fosco-UE5.9.
    M_VigiliaCena: superficies solidas/recortadas com VertexColor x Textura, Metal=0, Aspereza=1, Especular=0.
    M_LumeCena: ceu, portal e chamas (Unlit/Translucent) com Luz escalar."""
    for name, luminous in (('M_VigiliaCena', False), ('M_LumeCena', True)):
        if fetch(DEST+'/'+name):
            continue
        default = EL.load_asset('/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture')
        if default is None:
            default = EL.load_asset('/Engine/EngineResources/DefaultTexture.DefaultTexture')
        if default is None:
            raise RuntimeError('Textura branca do motor indisponivel')
        mat=Tools.create_asset(name,DEST,ue.Material,ue.MaterialFactoryNew())
        if not mat: raise RuntimeError(name)
        try:
            mat.set_editor_property('two_sided',True)
            for flag in ('used_with_procedural_mesh','used_with_skeletal_mesh','used_with_static_mesh','used_with_instanced_static_meshes'):
                try: mat.set_editor_property(flag,True)
                except Exception: pass
            if luminous:
                mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
                mat.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
            else:
                mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_MASKED)
            def make(typ,x,y,**opts):
                e=ML.create_material_expression(mat,getattr(ue,'MaterialExpression'+typ),x,y)
                for k,v in opts.items():e.set_editor_property(k,v)
                return e
            def con(a,b,p,q=''):
                if ML.connect_material_expressions(a,q,b,p):return
                if p=='UVs' and ML.connect_material_expressions(a,q,b,''):return
                raise RuntimeError(('conexao',name,p,q))
            def prop(a,p,channel=''):
                if not ML.connect_material_property(a,channel,p):raise RuntimeError(('saida',name,str(p)))
            cor=make('TextureSampleParameter2D',-820,-360,parameter_name='Cor',texture=default)
            vert=make('VertexColor',-730,-40)
            base=make('Multiply',-470,-220)
            con(cor,base,'A','')
            con(vert,base,'B','')
            if luminous:
                luz=make('ScalarParameter',-470,190,parameter_name='Luz',default_value=1.0)
                out=make('Multiply',-220,20)
                con(base,out,'A','')
                con(luz,out,'B','')
                prop(out,MP.MP_EMISSIVE_COLOR)
                prop(cor,MP.MP_OPACITY,'A')
            else:
                prop(base,MP.MP_BASE_COLOR)
                prop(cor,MP.MP_OPACITY_MASK,'A')
                prop(make('ScalarParameter',-460,130,parameter_name='Metal',default_value=0.0),MP.MP_METALLIC)
                prop(make('ScalarParameter',-460,240,parameter_name='Aspereza',default_value=1.0),MP.MP_ROUGHNESS)
                prop(make('ScalarParameter',-460,350,parameter_name='Especular',default_value=0.0),MP.MP_SPECULAR)
            ML.layout_material_expressions(mat)
            ML.recompile_material(mat)
            if not EL.save_loaded_asset(mat,False): raise RuntimeError('Falha ao salvar '+name)
            ue.log('Vigilia cena | material pronto '+DEST+'/'+name)
        except Exception:
            ue.log_error('Material da cena incompleto em '+DEST+'/'+name+'. Corrija a causa antes de refazer.')
            raise
def run():
    data=json.loads((ROOT/'Chamber.json').read_text(encoding='utf8'))
    if not EL.does_directory_exist(DEST):EL.make_directory(DEST)
    author_matte()
    author_cena()
    files={m['texture'] for m in data['materials'] if m['texture']}
    files.update(f.name for f in ROOT.glob('UI_*.png'))
    tex={n:active_texture(ROOT/n) for n in sorted(files)}
    used={s['mat'] for s in data['sections']}
    for mat in data['materials']:
        if mat['name'] in used: author(mat,tex)
    missing=[x for x in used if not fetch(DEST+'/M_'+x)]
    if missing:raise RuntimeError(str(missing))
    ue.log('ASTRARIO PRONTO | %d materiais | %d texturas. Aguarde a compilacao dos shaders e inicie Play.'%(len(used),len(tex)))
if __name__=='__main__':run()
