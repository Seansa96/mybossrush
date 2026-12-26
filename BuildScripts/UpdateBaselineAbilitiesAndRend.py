"""Idempotent updater for baseline Rend/Interrupt starting abilities and Rend's +5 Mana per tick."""
import unreal

assets = unreal.EditorAssetLibrary

rend_path = '/Game/Testing/DA_AdventurersRend'
interrupt_path = '/Game/Testing/DA_AdventurersInterrupt'
vendor_bp_path = '/Game/Blueprints/Encounter/BP_EncounterVendor'

rend = assets.load_asset(rend_path)
interrupt = assets.load_asset(interrupt_path)
if not rend or not interrupt:
    raise RuntimeError('Missing DA_AdventurersRend or DA_AdventurersInterrupt')

rend_changed = False
if not rend.get_editor_property('is_starting_ability'):
    rend.set_editor_property('is_starting_ability', True)
    rend_changed = True
if rend.get_editor_property('progression_tier') != 0:
    rend.set_editor_property('progression_tier', 0)
    rend_changed = True
if str(rend.get_editor_property('unlock_source_label')) != 'Starting Ability':
    rend.set_editor_property('unlock_source_label', 'Starting Ability')
    rend_changed = True
if rend.get_editor_property('do_t_tick_resource_gain') <= 0.0:
    rend.set_editor_property('do_t_tick_resource_type', unreal.ResourceType.MANA)
    rend.set_editor_property('do_t_tick_resource_gain', 5.0)
    rend_changed = True
desc_str = str(rend.get_editor_property('description'))
if 'mana' not in desc_str.lower():
    sep = ' ' if desc_str and not desc_str.endswith(' ') else ''
    rend.set_editor_property('description', f'{desc_str}{sep}Restores 5 Mana per bleed tick.')
    rend_changed = True
if rend_changed:
    if not assets.save_loaded_asset(rend, only_if_is_dirty=False):
        raise RuntimeError(f'Failed to save {rend_path}')

int_changed = False
if not interrupt.get_editor_property('is_starting_ability'):
    interrupt.set_editor_property('is_starting_ability', True)
    int_changed = True
if interrupt.get_editor_property('progression_tier') != 0:
    interrupt.set_editor_property('progression_tier', 0)
    int_changed = True
if str(interrupt.get_editor_property('unlock_source_label')) != 'Starting Ability':
    interrupt.set_editor_property('unlock_source_label', 'Starting Ability')
    int_changed = True
if int_changed:
    if not assets.save_loaded_asset(interrupt, only_if_is_dirty=False):
        raise RuntimeError(f'Failed to save {interrupt_path}')

# Remove starting abilities (Rend & Interrupt) from BP_EncounterVendor's AbilityOffers so vendor only sells unlockables
vendor_cls = assets.load_blueprint_class(vendor_bp_path)
if vendor_cls:
    vendor_cdo = unreal.get_default_object(vendor_cls)
    offers = list(vendor_cdo.get_editor_property('ability_offers'))
    filtered = [o for o in offers if not (o.get_editor_property('ability') and o.get_editor_property('ability').get_editor_property('is_starting_ability'))]
    if len(filtered) != len(offers):
        vendor_cdo.set_editor_property('ability_offers', filtered)
        if not assets.save_asset(vendor_bp_path, only_if_is_dirty=False):
            raise RuntimeError(f'Failed to save {vendor_bp_path}')

unreal.log(
    f"BASELINE_AND_REND_UPDATED rend_mana_tick={rend.get_editor_property('do_t_tick_resource_gain')} "
    f"rend_start={rend.get_editor_property('is_starting_ability')} "
    f"int_start={interrupt.get_editor_property('is_starting_ability')}"
)
