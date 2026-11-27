"""Dump L_Harbor actors (class, label, location, bounds, folder) to Saved/p16e_level.log (commandlet, editor closed)."""
import unreal
unreal.EditorLoadingAndSavingUtils.load_map("/Game/CruiseShip/Maps/L_Harbor")
out = []
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    o, e = a.get_actor_bounds(False)
    l = a.get_actor_location()
    out.append("%-28s %-34s folder=%-20s loc=(%.0f,%.0f,%.0f) ext=(%.0f,%.0f,%.0f) tags=%s" % (
        a.get_class().get_name()[:28], a.get_actor_label()[:34], str(a.get_folder_path())[:20], l.x, l.y, l.z, e.x, e.y, e.z,
        [str(t) for t in a.tags]))
open("C:/UnrealProjects/MyProject/Saved/p16e_level.log", "w", encoding="utf-8").write("\n".join(sorted(out)))
