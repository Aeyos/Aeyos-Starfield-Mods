target("DontTouchMyFavs")
    set_version("2.1.0")
    add_rules("commonlibsf.plugin", {
        name = "DontTouchMyFavs",
        author = "Aeyos",
        description = "Lock inventory items so they cannot be dropped, stored or sold",
        options = {
            address_library = true,
            layout_dependent = true
        }
    })
    add_rules("mod.plugin")
    add_files("src/**.cpp")
    add_headerfiles("src/**.h")

target("DontTouchMyFavsTests")
    add_rules("mod.tests")
    add_files("$(projectdir)/tests/DontTouchMyFavsTests.cpp", "src/LockStore.cpp", "src/Settings.cpp")
