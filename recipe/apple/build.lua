-- sonia-prime: its headers (sonia/, agnostic/, applied/) and, unless the option
-- headers-only is on, the static library of its core through the recipe's CMakeLists.txt (from the recipe's directory,
-- with the checkout as SONIA_SOURCE). With headers-only the package is the headers slice alone (recipe-toml.md 11.3).
-- The library holds the core and the parts of the option features (SONIA_FEATURES), compiled with the headers of the
-- dependencies those bring (zlib, bzip2, LZMA, OpenSSL, Lua, ICU; zlib's are the system's where the recipe has none).
-- The same file in recipe/windows, recipe/linux, recipe/android and recipe/apple: keep them identical.

-- build_config.hpp: the build's name and revision (BUILD_ID), which a bundle of the consumer's reports too (efs-core's
-- efs_bundle.cpp), with the sonia_revision.hpp of its own build when it has one
local header_patterns = { "build_config.hpp", "sonia/**/*.hpp", "sonia/**/*.ipp", "sonia/**/*.h", "agnostic/**/*.hpp",
    "agnostic/**/*.ipp", "applied/*.hpp" }

local function install_headers(slice)
    local include = slice.prefix .. "/include"
    for _, pattern in ipairs(header_patterns) do
        for _, path in ipairs(otok.glob(pattern, slice.source)) do
            otok.copy(path, include .. path:sub(#slice.source + 1))
        end
    end
    return include
end

-- what each feature needs among the others (recipe.toml, the option features)
local feature_requires = {
    net = { "services" }, ["io-cache"] = { "net" }, ["http-default"] = { "net" }, echo = { "net" },
    transceiver = { "net" }, ssl = { "net" }, registry = { "services" }, bookkeeper = { "services" },
    tenger = { "lua", "services" },
}

-- the features asked for, checked: what each needs is there
local function check_features(slice, options)
    local features = options.features
    local present = {}
    for _, name in ipairs(features) do present[name] = true end
    for _, name in ipairs(features) do
        for _, required in ipairs(feature_requires[name] or {}) do
            if not present[required] then
                error("sonia-prime: the feature " .. name .. " needs the feature " .. required .. " (features = [...])")
            end
        end
    end
    return features
end

function build(slice, options, deps)
    local include = install_headers(slice)
    if options["headers-only"] then
        if #options.features > 0 then
            error("sonia-prime: the features are parts of the library, which headers-only does not build")
        end
        return { libraries = {}, headers = include }
    end

    local features = check_features(slice, options)
    local includes = {}
    for _, name in ipairs({ "boost", "numetron", "dataforge", "lexertl" }) do table.insert(includes, deps[name].include) end
    local feature_includes = {}
    for _, name in ipairs({ "zlib", "bzip2", "lzma", "openssl", "lua", "icu4c" }) do
        if deps[name] then table.insert(feature_includes, deps[name].include) end
    end
    otok.cmake{ source = slice.recipe, defines = {
        SONIA_SOURCE = slice.source,
        SONIA_DEPENDENCY_INCLUDES = table.concat(includes, ";"),
        SONIA_FEATURES = table.concat(features, ";"),
        SONIA_FEATURE_INCLUDES = table.concat(feature_includes, ";"),
        SONIA_BOOST_DYNAMIC = deps.boost.linkage == "dynamic",
        CMAKE_POSITION_INDEPENDENT_CODE = slice.os ~= "windows",
    } }
    local function library(name)
        return otok.glob("lib/" .. name .. ".lib", slice.prefix)[1] or otok.glob("lib/lib" .. name .. ".a", slice.prefix)[1]
    end
    return { libraries = { ["sonia-prime"] = library("sonia-prime"), ["sonia-prime-tests"] = library("sonia-prime-tests"),
        ["sonia-prime-tests-main"] = library("sonia-prime-tests-main") }, headers = include }
end
