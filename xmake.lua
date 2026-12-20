set_xmakever("3.0.9")

set_project("DontTouchMyFavs")
set_version("1.0.3")
set_license("GPL-3.0-or-later")
set_languages("c++23")
set_warnings("allextra")
set_encodings("utf-8")

add_rules("mode.debug", "mode.releasedbg", "mode.release")
add_defines("NOMINMAX", "WIN32_LEAN_AND_MEAN")
add_cxxflags("/UMAX_PATH", "/UERROR", { tools = "cl", force = true })

local commonlibsf = os.getenv("COMMONLIBSF_PATH") or "extern/CommonLibSF-Modern"
includes(commonlibsf)

add_requires("nlohmann_json")
add_requires("spdlog 1.16.0")

target("DontTouchMyFavs")
    add_rules("commonlibsf.plugin", {
        name = "DontTouchMyFavs",
        author = "Aeyos",
        description = "Locks Starfield inventory and container items",
        options = {
            address_library = true,
            sig_scanning = false,
            no_struct_use = false,
            layout_dependent = true
        }
    })
    add_packages("nlohmann_json")
    add_packages("spdlog")
    add_files("Plugin/src/**.cpp")
    add_headerfiles("Plugin/src/**.h")
    add_includedirs("Plugin/src")
    set_pcxxheader("Plugin/src/PCH.h")
