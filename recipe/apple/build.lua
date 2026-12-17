-- sonia-prime: its headers (sonia/, agnostic/, applied/) and, unless the option
-- headers-only is on, the static library of its core through the recipe's CMakeLists.txt (from the recipe's directory,
-- with the checkout as SONIA_SOURCE). With headers-only the package is the headers slice alone (recipe-toml.md 11.3).
-- The same file in recipe/windows, recipe/linux, recipe/android and recipe/apple: keep them identical.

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
    return { libraries = { ["sonia-prime"] = library("sonia-prime"), ["sonia-prime-tests"] = library("sonia-prime-tests"),
        ["sonia-prime-tests-main"] = library("sonia-prime-tests-main") }, headers = include }
end
