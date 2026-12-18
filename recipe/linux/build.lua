-- sonia-prime: its headers (sonia/, agnostic/, applied/) and, unless the option
-- headers-only is on, the static library of its core through the recipe's CMakeLists.txt (from the recipe's directory,
-- with the checkout as SONIA_SOURCE). With headers-only the package is the headers slice alone (recipe-toml.md 11.3).
-- The same file in recipe/windows, recipe/linux, recipe/android and recipe/apple: keep them identical, but for Angel
-- (build_angel), which this Linux variant alone builds: in the tool slice, with the option angel.

local header_patterns = { "sonia/**/*.hpp", "sonia/**/*.ipp", "sonia/**/*.h", "agnostic/**/*.hpp", "agnostic/**/*.ipp",
    "applied/*.hpp" }

local function install_headers(slice)
    local include = slice.prefix .. "/include"
    for _, pattern in ipairs(header_patterns) do
        for _, path in ipairs(otok.glob(pattern, slice.source)) do
            otok.copy(path, include .. path:sub(#slice.source + 1))
        end
    end
    return include
end

-- Angel: angel/CMakeLists.txt builds sonia-prime-lib, sonia-prime and angel from the checkout, each dependency given
-- as its include directory, libraries and defines (ANGEL_DEP_<NAME>_*); returns the program's path
local angel_dependencies = { "boost", "numetron", "dataforge", "lexertl", "openssl", "lua", "lzma", "zlib", "bzip2" }

local function build_angel(slice, options, deps)
    if not options.angel then
        error("sonia-prime as a tool builds Angel: give it the option angel (options = { angel = true })")
    end
    local defines = { SONIA_SOURCE = slice.source }
    for _, name in ipairs(angel_dependencies) do
        local dep = deps[name]
        local libraries = {}
        for _, path in pairs(dep.libraries) do table.insert(libraries, path) end
        table.sort(libraries)
        local key = "ANGEL_DEP_" .. name:upper()
        defines[key .. "_INCLUDE"] = dep.include
        defines[key .. "_LIBRARIES"] = table.concat(libraries, ";")
        defines[key .. "_DEFINES"] = table.concat(dep.defines, ";")
    end
    otok.cmake{ source = slice.recipe .. "/angel", build = slice.build .. "/angel", defines = defines }
    return slice.prefix .. "/bin/angel"
end

function build(slice, options, deps)
    local include = install_headers(slice)
    if options["headers-only"] then
        return { libraries = {}, headers = include }
    end

    local includes = {}
    for _, name in ipairs({ "boost", "numetron", "dataforge", "lexertl" }) do table.insert(includes, deps[name].include) end
    otok.cmake{ source = slice.recipe, defines = {
        SONIA_SOURCE = slice.source,
        SONIA_DEPENDENCY_INCLUDES = table.concat(includes, ";"),
        SONIA_BOOST_DYNAMIC = deps.boost.linkage == "dynamic",
        CMAKE_POSITION_INDEPENDENT_CODE = slice.os ~= "windows",
    } }
    local function library(name)
        return otok.glob("lib/" .. name .. ".lib", slice.prefix)[1] or otok.glob("lib/lib" .. name .. ".a", slice.prefix)[1]
    end
    local result = { libraries = { ["sonia-prime"] = library("sonia-prime"),
        ["sonia-prime-tests"] = library("sonia-prime-tests"),
        ["sonia-prime-tests-main"] = library("sonia-prime-tests-main") }, headers = include }
    if slice.is_tool then
        result.programs = { angel = build_angel(slice, options, deps) }
    end
    return result
end
