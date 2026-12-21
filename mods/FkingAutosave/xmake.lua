target("FkingAutosave")
    set_version("1.0.0")
    add_rules("commonlibsf.plugin", {
        name = "FkingAutosave",
        author = "Aeyos",
        description = "Autosave every few minutes and keep an hourly save forever",
        options = {
            address_library = true,
            layout_dependent = true
        }
    })
    add_rules("mod.plugin")
    add_files("src/**.cpp")
    add_headerfiles("src/**.h")

target("FkingAutosaveTests")
    add_rules("mod.tests")
    add_files("$(projectdir)/tests/FkingAutosaveTests.cpp", "src/SaveNames.cpp", "src/Settings.cpp")
