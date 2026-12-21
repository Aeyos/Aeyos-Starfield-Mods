set_xmakever("3.0.9")

-- Starfield SFSE mods. Each mod lives in mods/<Name> and has its own version, tests and archive.
set_project("StarfieldMods")
set_license("GPL-3.0-or-later")
set_languages("c++23")
set_warnings("allextra")
set_encodings("utf-8")

add_rules("mode.debug", "mode.releasedbg", "mode.release")

includes(os.getenv("COMMONLIBSF_PATH") or "extern/CommonLibSF-Modern")

-- Settings every mod's plugin shares.
rule("mod.plugin")
    on_load(function (target)
        -- build only; Package-Release.ps1 makes the installable archive
        target:set("values", "commonlib.plugin.install", false)
        -- windows.h must not clash with the names CommonLib declares
        target:add("defines", "NOMINMAX", "WIN32_LEAN_AND_MEAN", "NOGDI")
        target:add("files", path.join(os.projectdir(), "shared/*.cpp"))
        target:add("includedirs", path.join(target:scriptdir(), "src"), path.join(os.projectdir(), "shared"))
        target:set("pcxxheader", path.join(target:scriptdir(), "src/PCH.h"))
    end)
rule_end()

-- Offline tests, run from the repository root: xmake build -g tests && xmake run <Mod>Tests
rule("mod.tests")
    on_load(function (target)
        target:set("kind", "binary")
        target:set("default", false)
        target:set("group", "tests")
        target:set("rundir", os.projectdir())
        target:add("files", path.join(os.projectdir(), "shared/*.cpp"))
        target:add("includedirs", path.join(target:scriptdir(), "src"), path.join(os.projectdir(), "shared"))
        target:add("cxxflags", "/EHsc")
    end)
rule_end()

includes("mods/*/xmake.lua")
