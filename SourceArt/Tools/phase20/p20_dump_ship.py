"""Phase 20: list what is attached to the cruise ship in L_Harbor and any water exclusion volumes (why a hole stays in the sea)."""
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level("/Game/CruiseShip/Maps/L_Harbor")
for a in eas.get_all_level_actors():
    cn = a.get_class().get_name()
    if "Cruise" in cn or "Exclusion" in cn or "Water" in cn:
        par = a.get_attach_parent_actor()
        unreal.log_warning("P20DUMP %s %s parent=%s loc=%s" % (a.get_name(), cn, par.get_name() if par else None, a.get_actor_location()))
        if "Cruise" in cn:
            for c in a.get_components_by_class(unreal.ActorComponent):
                unreal.log_warning("P20DUMP   comp %s %s" % (c.get_name(), c.get_class().get_name()))
