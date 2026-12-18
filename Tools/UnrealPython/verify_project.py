import unreal
cls = unreal.load_class(None, "/Script/IstanbulLivingCity.IstanbulGameMode")
unreal.log("ILC_VERIFY engine=" + unreal.SystemLibrary.get_engine_version())
unreal.log("ILC_VERIFY project=" + unreal.SystemLibrary.get_project_directory())
unreal.log("ILC_VERIFY gamemode_class=" + (cls.get_name() if cls else "MISSING"))
