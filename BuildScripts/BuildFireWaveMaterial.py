"""Create only the missing two-sided, unlit vertex-heat material."""
import unreal as u

folder = '/Game/Effects/Infernal'
name = 'M_FireWave'
if not u.EditorAssetLibrary.does_asset_exist(folder + '/' + name):
    lib = u.MaterialEditingLibrary
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('two_sided', True)
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    heat = lib.create_material_expression(mat, u.MaterialExpressionVertexColor, -600, -100)
    strength = lib.create_material_expression(mat, u.MaterialExpressionScalarParameter, -600, 100)
    strength.set_editor_property('parameter_name', 'Glow')
    strength.set_editor_property('default_value', 3.5)
    mul = lib.create_material_expression(mat, u.MaterialExpressionMultiply, -260, 0)
    assert lib.connect_material_expressions(heat, '', mul, 'A')
    assert lib.connect_material_expressions(strength, '', mul, 'B')
    assert lib.connect_material_property(mul, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.recompile_material(mat)
    assert u.EditorAssetLibrary.save_loaded_asset(mat)
u.log('FIRE_WAVE_MATERIAL_READY')
