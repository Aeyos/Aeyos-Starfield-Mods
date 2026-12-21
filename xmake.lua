set_xmakever("3.0.9")

set_project("DontTouchMyFavs")
set_version("2.1.0")
set_license("GPL-3.0-or-later")
set_languages("c++23")
set_warnings("allextra")
set_encodings("utf-8")

add_rules("mode.debug", "mode.releasedbg", "mode.release")

includes(os.getenv("COMMONLIBSF_PATH") or "extern/CommonLibSF-Modern")

target("DontTouchMyFavs")
    add_rules("commonlibsf.plugin", {
        name = "DontTouchMyFavs",
        author = "Aeyos",
        description = "Lock inventory items so they cannot be dropped, stored or sold",
        options = {
            address_library = true,
            layout_dependent = true
        }
    })
    -- build only; Package-Release.ps1 makes the installable archive
    set_values("commonlib.plugin.install", false)
    -- windows.h must not clash with the names CommonLib declares
    add_defines("NOMINMAX", "WIN32_LEAN_AND_MEAN", "NOGDI")
    add_files("Plugin/src/**.cpp")
    add_headerfiles("Plugin/src/**.h")
    add_includedirs("Plugin/src")
    set_pcxxheader("Plugin/src/PCH.h")

-- offline tests: xmake build tests && xmake run tests
target("tests")
    set_kind("binary")
    set_default(false)
    set_rundir("$(projectdir)")
    add_files("tests/*.cpp", "Plugin/src/LockStore.cpp", "Plugin/src/Settings.cpp")
    add_includedirs("Plugin/src")
    add_cxxflags("/EHsc")
