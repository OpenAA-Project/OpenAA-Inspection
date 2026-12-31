# CMakeLists.txt generated from World3D.vcxproj
# WARNING: This is an automatically generated file. Manual edits may be overwritten.
# VCXPROJ-to-CMAKE limitations:
# - MSBuild macros (e.g., $(SolutionDir)) may not be translated correctly.
# - Complex conditions (custom platforms, etc.) are likely ignored.
# - Linked libraries (e.g., system libs, other projects) may be incomplete.

cmake_minimum_required(VERSION 3.16)

project(World3D LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(WIN32)
    add_compile_definitions(WIN32 _WINDOWS)
endif()

if(UNIX)
    # Dead code stripping (remove unused functions/data)
    add_compile_options(-ffunction-sections -fdata-sections)
    add_link_options("-Wl,--gc-sections")
    # Allow multiple definitions to mimic MSVC static library linking behavior
    add_link_options("-Wl,--allow-multiple-definition")

    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # Linux / Raspberry Pi specific settings
    endif()
endif()

# Find Qt6
find_package(Qt6 REQUIRED COMPONENTS Core Sql Widgets Core5Compat Gui Network)

# Find OpenMP
find_package(OpenMP REQUIRED)

set(PROJECT_SOURCES
    "../../Open/AlgorithmCommon.cpp"
    "../../Open/SystemVersion.cpp"
    "XStepFile.cpp"
    "XWorld3D.cpp"
    "XWorld3DFastAlloc.cpp"
    "XWorld3DGpuRenderer.cpp"
    "XWorld3DItem.cpp"
    "World3D.cpp"
)

set(PROJECT_HEADERS
    "world3d_global.h"
    "World3D.h"
    "XStepFile.h"
    "XWorld3D.h"
    "XWorld3DFastAlloc.h"
    "XWorld3DGpuRenderer.h"
)

# Define the target
add_library(${PROJECT_NAME} SHARED
    ${PROJECT_SOURCES}
    ${PROJECT_HEADERS}
)

# === Configuration-specific sources ===
if(DEFINED PROJECT_SOURCES_DEBUG)
    target_sources(${PROJECT_NAME} PRIVATE $<$<CONFIG:Debug>:${PROJECT_SOURCES_DEBUG}>)
endif()

if(DEFINED PROJECT_SOURCES_RELEASE)
    target_sources(${PROJECT_NAME} PRIVATE $<$<CONFIG:Release>:${PROJECT_SOURCES_RELEASE}>)
endif()

# === Configuration-specific settings ===

target_include_directories(${PROJECT_NAME} PRIVATE
    $<$<CONFIG:Debug>:
        "$(OCCT)/inc"
        "../../Open"
    >
)

target_link_directories(${PROJECT_NAME} PRIVATE
    $<$<CONFIG:Debug>:
        "$(OCCT)/win64/vc14/lib"
        "../../Lib/Release"
    >
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    $<$<CONFIG:Debug>:
        "WORLD3D_LIB"
    >
)

if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        $<$<CONFIG:Debug>:"Component.lib">
        $<$<CONFIG:Debug>:"TKMath.lib">
        $<$<CONFIG:Debug>:"EditPasswordOnControl.lib">
        $<$<CONFIG:Debug>:"TKCDF.lib">
        $<$<CONFIG:Debug>:"TKDESTEP.lib">
        $<$<CONFIG:Debug>:"TKLCAF.lib">
        $<$<CONFIG:Debug>:"TKCAF.lib">
        $<$<CONFIG:Debug>:"TKG2d.lib">
        $<$<CONFIG:Debug>:"TKGeomBase.lib">
        $<$<CONFIG:Debug>:"TKTopAlgo.lib">
        $<$<CONFIG:Debug>:"ServiceForAlgorithm.lib">
        $<$<CONFIG:Debug>:"TKGeomAlgo.lib">
        $<$<CONFIG:Debug>:"ModelPageItem.lib">
        $<$<CONFIG:Debug>:"TKMesh.lib">
        $<$<CONFIG:Debug>:"TKernel.lib">
        $<$<CONFIG:Debug>:"TKXCAF.lib">
        $<$<CONFIG:Debug>:"ServiceLib.lib">
        $<$<CONFIG:Debug>:"TKBRep.lib">
        $<$<CONFIG:Debug>:"TKXSBase.lib">
        $<$<CONFIG:Debug>:"CommonGUIDLL.lib">
        $<$<CONFIG:Debug>:"TKG3d.lib">
    )
elseif(UNIX)
    # --- Dynamic Library Linking for Component (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(COMPONENT_SHARED_LIB_DEBUG NAMES Component PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(COMPONENT_SHARED_LIB_DEBUG)
        set(COMPONENT_FINAL_LIB_DEBUG ${COMPONENT_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(COMPONENT_STATIC_LIB_DEBUG NAMES libComponent.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(COMPONENT_STATIC_LIB_DEBUG)
            set(COMPONENT_FINAL_LIB_DEBUG ${COMPONENT_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(COMPONENT_FINAL_LIB_DEBUG Component)
        endif()
    endif()

    # --- Dynamic Library Linking for TKMath (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKMATH_SHARED_LIB_DEBUG NAMES TKMath PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKMATH_SHARED_LIB_DEBUG)
        set(TKMATH_FINAL_LIB_DEBUG ${TKMATH_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKMATH_STATIC_LIB_DEBUG NAMES libTKMath.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKMATH_STATIC_LIB_DEBUG)
            set(TKMATH_FINAL_LIB_DEBUG ${TKMATH_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKMATH_FINAL_LIB_DEBUG TKMath)
        endif()
    endif()

    # --- Dynamic Library Linking for EditPasswordOnControl (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(EDITPASSWORDONCONTROL_SHARED_LIB_DEBUG NAMES EditPasswordOnControl PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(EDITPASSWORDONCONTROL_SHARED_LIB_DEBUG)
        set(EDITPASSWORDONCONTROL_FINAL_LIB_DEBUG ${EDITPASSWORDONCONTROL_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(EDITPASSWORDONCONTROL_STATIC_LIB_DEBUG NAMES libEditPasswordOnControl.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(EDITPASSWORDONCONTROL_STATIC_LIB_DEBUG)
            set(EDITPASSWORDONCONTROL_FINAL_LIB_DEBUG ${EDITPASSWORDONCONTROL_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(EDITPASSWORDONCONTROL_FINAL_LIB_DEBUG EditPasswordOnControl)
        endif()
    endif()

    # --- Dynamic Library Linking for TKCDF (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKCDF_SHARED_LIB_DEBUG NAMES TKCDF PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKCDF_SHARED_LIB_DEBUG)
        set(TKCDF_FINAL_LIB_DEBUG ${TKCDF_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKCDF_STATIC_LIB_DEBUG NAMES libTKCDF.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKCDF_STATIC_LIB_DEBUG)
            set(TKCDF_FINAL_LIB_DEBUG ${TKCDF_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKCDF_FINAL_LIB_DEBUG TKCDF)
        endif()
    endif()

    # --- Dynamic Library Linking for TKDESTEP (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKDESTEP_SHARED_LIB_DEBUG NAMES TKDESTEP PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKDESTEP_SHARED_LIB_DEBUG)
        set(TKDESTEP_FINAL_LIB_DEBUG ${TKDESTEP_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKDESTEP_STATIC_LIB_DEBUG NAMES libTKDESTEP.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKDESTEP_STATIC_LIB_DEBUG)
            set(TKDESTEP_FINAL_LIB_DEBUG ${TKDESTEP_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKDESTEP_FINAL_LIB_DEBUG TKDESTEP)
        endif()
    endif()

    # --- Dynamic Library Linking for TKLCAF (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKLCAF_SHARED_LIB_DEBUG NAMES TKLCAF PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKLCAF_SHARED_LIB_DEBUG)
        set(TKLCAF_FINAL_LIB_DEBUG ${TKLCAF_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKLCAF_STATIC_LIB_DEBUG NAMES libTKLCAF.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKLCAF_STATIC_LIB_DEBUG)
            set(TKLCAF_FINAL_LIB_DEBUG ${TKLCAF_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKLCAF_FINAL_LIB_DEBUG TKLCAF)
        endif()
    endif()

    # --- Dynamic Library Linking for TKCAF (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKCAF_SHARED_LIB_DEBUG NAMES TKCAF PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKCAF_SHARED_LIB_DEBUG)
        set(TKCAF_FINAL_LIB_DEBUG ${TKCAF_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKCAF_STATIC_LIB_DEBUG NAMES libTKCAF.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKCAF_STATIC_LIB_DEBUG)
            set(TKCAF_FINAL_LIB_DEBUG ${TKCAF_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKCAF_FINAL_LIB_DEBUG TKCAF)
        endif()
    endif()

    # --- Dynamic Library Linking for TKG2d (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKG2D_SHARED_LIB_DEBUG NAMES TKG2d PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKG2D_SHARED_LIB_DEBUG)
        set(TKG2D_FINAL_LIB_DEBUG ${TKG2D_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKG2D_STATIC_LIB_DEBUG NAMES libTKG2d.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKG2D_STATIC_LIB_DEBUG)
            set(TKG2D_FINAL_LIB_DEBUG ${TKG2D_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKG2D_FINAL_LIB_DEBUG TKG2d)
        endif()
    endif()

    # --- Dynamic Library Linking for TKGeomBase (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKGEOMBASE_SHARED_LIB_DEBUG NAMES TKGeomBase PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKGEOMBASE_SHARED_LIB_DEBUG)
        set(TKGEOMBASE_FINAL_LIB_DEBUG ${TKGEOMBASE_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKGEOMBASE_STATIC_LIB_DEBUG NAMES libTKGeomBase.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKGEOMBASE_STATIC_LIB_DEBUG)
            set(TKGEOMBASE_FINAL_LIB_DEBUG ${TKGEOMBASE_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKGEOMBASE_FINAL_LIB_DEBUG TKGeomBase)
        endif()
    endif()

    # --- Dynamic Library Linking for TKTopAlgo (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKTOPALGO_SHARED_LIB_DEBUG NAMES TKTopAlgo PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKTOPALGO_SHARED_LIB_DEBUG)
        set(TKTOPALGO_FINAL_LIB_DEBUG ${TKTOPALGO_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKTOPALGO_STATIC_LIB_DEBUG NAMES libTKTopAlgo.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKTOPALGO_STATIC_LIB_DEBUG)
            set(TKTOPALGO_FINAL_LIB_DEBUG ${TKTOPALGO_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKTOPALGO_FINAL_LIB_DEBUG TKTopAlgo)
        endif()
    endif()

    # --- Dynamic Library Linking for ServiceForAlgorithm (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(SERVICEFORALGORITHM_SHARED_LIB_DEBUG NAMES ServiceForAlgorithm PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(SERVICEFORALGORITHM_SHARED_LIB_DEBUG)
        set(SERVICEFORALGORITHM_FINAL_LIB_DEBUG ${SERVICEFORALGORITHM_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(SERVICEFORALGORITHM_STATIC_LIB_DEBUG NAMES libServiceForAlgorithm.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(SERVICEFORALGORITHM_STATIC_LIB_DEBUG)
            set(SERVICEFORALGORITHM_FINAL_LIB_DEBUG ${SERVICEFORALGORITHM_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(SERVICEFORALGORITHM_FINAL_LIB_DEBUG ServiceForAlgorithm)
        endif()
    endif()

    # --- Dynamic Library Linking for TKGeomAlgo (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKGEOMALGO_SHARED_LIB_DEBUG NAMES TKGeomAlgo PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKGEOMALGO_SHARED_LIB_DEBUG)
        set(TKGEOMALGO_FINAL_LIB_DEBUG ${TKGEOMALGO_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKGEOMALGO_STATIC_LIB_DEBUG NAMES libTKGeomAlgo.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKGEOMALGO_STATIC_LIB_DEBUG)
            set(TKGEOMALGO_FINAL_LIB_DEBUG ${TKGEOMALGO_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKGEOMALGO_FINAL_LIB_DEBUG TKGeomAlgo)
        endif()
    endif()

    # --- Dynamic Library Linking for ModelPageItem (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(MODELPAGEITEM_SHARED_LIB_DEBUG NAMES ModelPageItem PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(MODELPAGEITEM_SHARED_LIB_DEBUG)
        set(MODELPAGEITEM_FINAL_LIB_DEBUG ${MODELPAGEITEM_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(MODELPAGEITEM_STATIC_LIB_DEBUG NAMES libModelPageItem.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(MODELPAGEITEM_STATIC_LIB_DEBUG)
            set(MODELPAGEITEM_FINAL_LIB_DEBUG ${MODELPAGEITEM_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(MODELPAGEITEM_FINAL_LIB_DEBUG ModelPageItem)
        endif()
    endif()

    # --- Dynamic Library Linking for TKMesh (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKMESH_SHARED_LIB_DEBUG NAMES TKMesh PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKMESH_SHARED_LIB_DEBUG)
        set(TKMESH_FINAL_LIB_DEBUG ${TKMESH_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKMESH_STATIC_LIB_DEBUG NAMES libTKMesh.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKMESH_STATIC_LIB_DEBUG)
            set(TKMESH_FINAL_LIB_DEBUG ${TKMESH_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKMESH_FINAL_LIB_DEBUG TKMesh)
        endif()
    endif()

    # --- Dynamic Library Linking for TKernel (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKERNEL_SHARED_LIB_DEBUG NAMES TKernel PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKERNEL_SHARED_LIB_DEBUG)
        set(TKERNEL_FINAL_LIB_DEBUG ${TKERNEL_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKERNEL_STATIC_LIB_DEBUG NAMES libTKernel.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKERNEL_STATIC_LIB_DEBUG)
            set(TKERNEL_FINAL_LIB_DEBUG ${TKERNEL_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKERNEL_FINAL_LIB_DEBUG TKernel)
        endif()
    endif()

    # --- Dynamic Library Linking for TKXCAF (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKXCAF_SHARED_LIB_DEBUG NAMES TKXCAF PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKXCAF_SHARED_LIB_DEBUG)
        set(TKXCAF_FINAL_LIB_DEBUG ${TKXCAF_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKXCAF_STATIC_LIB_DEBUG NAMES libTKXCAF.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKXCAF_STATIC_LIB_DEBUG)
            set(TKXCAF_FINAL_LIB_DEBUG ${TKXCAF_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKXCAF_FINAL_LIB_DEBUG TKXCAF)
        endif()
    endif()

    # --- Dynamic Library Linking for ServiceLib (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(SERVICELIB_SHARED_LIB_DEBUG NAMES ServiceLib PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(SERVICELIB_SHARED_LIB_DEBUG)
        set(SERVICELIB_FINAL_LIB_DEBUG ${SERVICELIB_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(SERVICELIB_STATIC_LIB_DEBUG NAMES libServiceLib.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(SERVICELIB_STATIC_LIB_DEBUG)
            set(SERVICELIB_FINAL_LIB_DEBUG ${SERVICELIB_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(SERVICELIB_FINAL_LIB_DEBUG ServiceLib)
        endif()
    endif()

    # --- Dynamic Library Linking for TKBRep (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKBREP_SHARED_LIB_DEBUG NAMES TKBRep PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKBREP_SHARED_LIB_DEBUG)
        set(TKBREP_FINAL_LIB_DEBUG ${TKBREP_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKBREP_STATIC_LIB_DEBUG NAMES libTKBRep.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKBREP_STATIC_LIB_DEBUG)
            set(TKBREP_FINAL_LIB_DEBUG ${TKBREP_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKBREP_FINAL_LIB_DEBUG TKBRep)
        endif()
    endif()

    # --- Dynamic Library Linking for TKXSBase (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKXSBASE_SHARED_LIB_DEBUG NAMES TKXSBase PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKXSBASE_SHARED_LIB_DEBUG)
        set(TKXSBASE_FINAL_LIB_DEBUG ${TKXSBASE_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKXSBASE_STATIC_LIB_DEBUG NAMES libTKXSBase.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKXSBASE_STATIC_LIB_DEBUG)
            set(TKXSBASE_FINAL_LIB_DEBUG ${TKXSBASE_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKXSBASE_FINAL_LIB_DEBUG TKXSBase)
        endif()
    endif()

    # --- Dynamic Library Linking for CommonGUIDLL (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(COMMONGUIDLL_SHARED_LIB_DEBUG NAMES CommonGUIDLL PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(COMMONGUIDLL_SHARED_LIB_DEBUG)
        set(COMMONGUIDLL_FINAL_LIB_DEBUG ${COMMONGUIDLL_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(COMMONGUIDLL_STATIC_LIB_DEBUG NAMES libCommonGUIDLL.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(COMMONGUIDLL_STATIC_LIB_DEBUG)
            set(COMMONGUIDLL_FINAL_LIB_DEBUG ${COMMONGUIDLL_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(COMMONGUIDLL_FINAL_LIB_DEBUG CommonGUIDLL)
        endif()
    endif()

    # --- Dynamic Library Linking for TKG3d (Debug) ---
    # 1. First, search for the shared library (.so)
    find_library(TKG3D_SHARED_LIB_DEBUG NAMES TKG3d PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKG3D_SHARED_LIB_DEBUG)
        set(TKG3D_FINAL_LIB_DEBUG ${TKG3D_SHARED_LIB_DEBUG})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKG3D_STATIC_LIB_DEBUG NAMES libTKG3d.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKG3D_STATIC_LIB_DEBUG)
            set(TKG3D_FINAL_LIB_DEBUG ${TKG3D_STATIC_LIB_DEBUG})
        else()
            # Fallback if not found (e.g. system library)
            set(TKG3D_FINAL_LIB_DEBUG TKG3d)
        endif()
    endif()

    target_link_libraries(${PROJECT_NAME} PRIVATE
        $<$<CONFIG:Debug>:-Wl,--start-group>
        $<$<CONFIG:Debug>:${COMPONENT_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKMATH_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${EDITPASSWORDONCONTROL_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKCDF_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKDESTEP_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKLCAF_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKCAF_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKG2D_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKGEOMBASE_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKTOPALGO_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${SERVICEFORALGORITHM_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKGEOMALGO_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${MODELPAGEITEM_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKMESH_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKERNEL_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKXCAF_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${SERVICELIB_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKBREP_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKXSBASE_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${COMMONGUIDLL_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:${TKG3D_FINAL_LIB_DEBUG}>
        $<$<CONFIG:Debug>:-Wl,--end-group>
    )
endif()

if(MSVC)
endif()

# --- End of Debug ---

set_target_properties(${PROJECT_NAME} PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_SOURCE_DIR}/../../Algorithm"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_SOURCE_DIR}/../../Algorithm"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_SOURCE_DIR}/../../Algorithm"
)

if(CMAKE_BUILD_TYPE STREQUAL "Release" OR NOT CMAKE_BUILD_TYPE)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../../Algorithm"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../../Algorithm"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../../Algorithm"
    )
endif()

target_include_directories(${PROJECT_NAME} PRIVATE
    $<$<CONFIG:Release>:
        "$(OCCT)/inc"
        "../../Open"
    >
)

target_link_directories(${PROJECT_NAME} PRIVATE
    $<$<CONFIG:Release>:
        "$(OCCT)/win64/vc14/lib"
        "../../Lib/Release"
    >
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    $<$<CONFIG:Release>:
        "WORLD3D_LIB"
    >
)

if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        $<$<CONFIG:Release>:"Component.lib">
        $<$<CONFIG:Release>:"TKMath.lib">
        $<$<CONFIG:Release>:"EditPasswordOnControl.lib">
        $<$<CONFIG:Release>:"TKCDF.lib">
        $<$<CONFIG:Release>:"TKDESTEP.lib">
        $<$<CONFIG:Release>:"TKLCAF.lib">
        $<$<CONFIG:Release>:"TKCAF.lib">
        $<$<CONFIG:Release>:"TKG2d.lib">
        $<$<CONFIG:Release>:"TKGeomBase.lib">
        $<$<CONFIG:Release>:"TKTopAlgo.lib">
        $<$<CONFIG:Release>:"ServiceForAlgorithm.lib">
        $<$<CONFIG:Release>:"TKGeomAlgo.lib">
        $<$<CONFIG:Release>:"ModelPageItem.lib">
        $<$<CONFIG:Release>:"TKMesh.lib">
        $<$<CONFIG:Release>:"TKernel.lib">
        $<$<CONFIG:Release>:"TKXCAF.lib">
        $<$<CONFIG:Release>:"ServiceLib.lib">
        $<$<CONFIG:Release>:"TKBRep.lib">
        $<$<CONFIG:Release>:"TKXSBase.lib">
        $<$<CONFIG:Release>:"CommonGUIDLL.lib">
        $<$<CONFIG:Release>:"TKG3d.lib">
    )
elseif(UNIX)
    # --- Dynamic Library Linking for Component (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(COMPONENT_SHARED_LIB_RELEASE NAMES Component PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(COMPONENT_SHARED_LIB_RELEASE)
        set(COMPONENT_FINAL_LIB_RELEASE ${COMPONENT_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(COMPONENT_STATIC_LIB_RELEASE NAMES libComponent.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(COMPONENT_STATIC_LIB_RELEASE)
            set(COMPONENT_FINAL_LIB_RELEASE ${COMPONENT_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(COMPONENT_FINAL_LIB_RELEASE Component)
        endif()
    endif()

    # --- Dynamic Library Linking for TKMath (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKMATH_SHARED_LIB_RELEASE NAMES TKMath PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKMATH_SHARED_LIB_RELEASE)
        set(TKMATH_FINAL_LIB_RELEASE ${TKMATH_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKMATH_STATIC_LIB_RELEASE NAMES libTKMath.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKMATH_STATIC_LIB_RELEASE)
            set(TKMATH_FINAL_LIB_RELEASE ${TKMATH_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKMATH_FINAL_LIB_RELEASE TKMath)
        endif()
    endif()

    # --- Dynamic Library Linking for EditPasswordOnControl (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(EDITPASSWORDONCONTROL_SHARED_LIB_RELEASE NAMES EditPasswordOnControl PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(EDITPASSWORDONCONTROL_SHARED_LIB_RELEASE)
        set(EDITPASSWORDONCONTROL_FINAL_LIB_RELEASE ${EDITPASSWORDONCONTROL_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(EDITPASSWORDONCONTROL_STATIC_LIB_RELEASE NAMES libEditPasswordOnControl.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(EDITPASSWORDONCONTROL_STATIC_LIB_RELEASE)
            set(EDITPASSWORDONCONTROL_FINAL_LIB_RELEASE ${EDITPASSWORDONCONTROL_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(EDITPASSWORDONCONTROL_FINAL_LIB_RELEASE EditPasswordOnControl)
        endif()
    endif()

    # --- Dynamic Library Linking for TKCDF (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKCDF_SHARED_LIB_RELEASE NAMES TKCDF PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKCDF_SHARED_LIB_RELEASE)
        set(TKCDF_FINAL_LIB_RELEASE ${TKCDF_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKCDF_STATIC_LIB_RELEASE NAMES libTKCDF.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKCDF_STATIC_LIB_RELEASE)
            set(TKCDF_FINAL_LIB_RELEASE ${TKCDF_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKCDF_FINAL_LIB_RELEASE TKCDF)
        endif()
    endif()

    # --- Dynamic Library Linking for TKDESTEP (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKDESTEP_SHARED_LIB_RELEASE NAMES TKDESTEP PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKDESTEP_SHARED_LIB_RELEASE)
        set(TKDESTEP_FINAL_LIB_RELEASE ${TKDESTEP_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKDESTEP_STATIC_LIB_RELEASE NAMES libTKDESTEP.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKDESTEP_STATIC_LIB_RELEASE)
            set(TKDESTEP_FINAL_LIB_RELEASE ${TKDESTEP_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKDESTEP_FINAL_LIB_RELEASE TKDESTEP)
        endif()
    endif()

    # --- Dynamic Library Linking for TKLCAF (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKLCAF_SHARED_LIB_RELEASE NAMES TKLCAF PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKLCAF_SHARED_LIB_RELEASE)
        set(TKLCAF_FINAL_LIB_RELEASE ${TKLCAF_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKLCAF_STATIC_LIB_RELEASE NAMES libTKLCAF.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKLCAF_STATIC_LIB_RELEASE)
            set(TKLCAF_FINAL_LIB_RELEASE ${TKLCAF_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKLCAF_FINAL_LIB_RELEASE TKLCAF)
        endif()
    endif()

    # --- Dynamic Library Linking for TKCAF (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKCAF_SHARED_LIB_RELEASE NAMES TKCAF PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKCAF_SHARED_LIB_RELEASE)
        set(TKCAF_FINAL_LIB_RELEASE ${TKCAF_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKCAF_STATIC_LIB_RELEASE NAMES libTKCAF.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKCAF_STATIC_LIB_RELEASE)
            set(TKCAF_FINAL_LIB_RELEASE ${TKCAF_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKCAF_FINAL_LIB_RELEASE TKCAF)
        endif()
    endif()

    # --- Dynamic Library Linking for TKG2d (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKG2D_SHARED_LIB_RELEASE NAMES TKG2d PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKG2D_SHARED_LIB_RELEASE)
        set(TKG2D_FINAL_LIB_RELEASE ${TKG2D_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKG2D_STATIC_LIB_RELEASE NAMES libTKG2d.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKG2D_STATIC_LIB_RELEASE)
            set(TKG2D_FINAL_LIB_RELEASE ${TKG2D_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKG2D_FINAL_LIB_RELEASE TKG2d)
        endif()
    endif()

    # --- Dynamic Library Linking for TKGeomBase (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKGEOMBASE_SHARED_LIB_RELEASE NAMES TKGeomBase PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKGEOMBASE_SHARED_LIB_RELEASE)
        set(TKGEOMBASE_FINAL_LIB_RELEASE ${TKGEOMBASE_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKGEOMBASE_STATIC_LIB_RELEASE NAMES libTKGeomBase.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKGEOMBASE_STATIC_LIB_RELEASE)
            set(TKGEOMBASE_FINAL_LIB_RELEASE ${TKGEOMBASE_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKGEOMBASE_FINAL_LIB_RELEASE TKGeomBase)
        endif()
    endif()

    # --- Dynamic Library Linking for TKTopAlgo (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKTOPALGO_SHARED_LIB_RELEASE NAMES TKTopAlgo PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKTOPALGO_SHARED_LIB_RELEASE)
        set(TKTOPALGO_FINAL_LIB_RELEASE ${TKTOPALGO_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKTOPALGO_STATIC_LIB_RELEASE NAMES libTKTopAlgo.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKTOPALGO_STATIC_LIB_RELEASE)
            set(TKTOPALGO_FINAL_LIB_RELEASE ${TKTOPALGO_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKTOPALGO_FINAL_LIB_RELEASE TKTopAlgo)
        endif()
    endif()

    # --- Dynamic Library Linking for ServiceForAlgorithm (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(SERVICEFORALGORITHM_SHARED_LIB_RELEASE NAMES ServiceForAlgorithm PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(SERVICEFORALGORITHM_SHARED_LIB_RELEASE)
        set(SERVICEFORALGORITHM_FINAL_LIB_RELEASE ${SERVICEFORALGORITHM_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(SERVICEFORALGORITHM_STATIC_LIB_RELEASE NAMES libServiceForAlgorithm.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(SERVICEFORALGORITHM_STATIC_LIB_RELEASE)
            set(SERVICEFORALGORITHM_FINAL_LIB_RELEASE ${SERVICEFORALGORITHM_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(SERVICEFORALGORITHM_FINAL_LIB_RELEASE ServiceForAlgorithm)
        endif()
    endif()

    # --- Dynamic Library Linking for TKGeomAlgo (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKGEOMALGO_SHARED_LIB_RELEASE NAMES TKGeomAlgo PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKGEOMALGO_SHARED_LIB_RELEASE)
        set(TKGEOMALGO_FINAL_LIB_RELEASE ${TKGEOMALGO_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKGEOMALGO_STATIC_LIB_RELEASE NAMES libTKGeomAlgo.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKGEOMALGO_STATIC_LIB_RELEASE)
            set(TKGEOMALGO_FINAL_LIB_RELEASE ${TKGEOMALGO_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKGEOMALGO_FINAL_LIB_RELEASE TKGeomAlgo)
        endif()
    endif()

    # --- Dynamic Library Linking for ModelPageItem (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(MODELPAGEITEM_SHARED_LIB_RELEASE NAMES ModelPageItem PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(MODELPAGEITEM_SHARED_LIB_RELEASE)
        set(MODELPAGEITEM_FINAL_LIB_RELEASE ${MODELPAGEITEM_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(MODELPAGEITEM_STATIC_LIB_RELEASE NAMES libModelPageItem.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(MODELPAGEITEM_STATIC_LIB_RELEASE)
            set(MODELPAGEITEM_FINAL_LIB_RELEASE ${MODELPAGEITEM_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(MODELPAGEITEM_FINAL_LIB_RELEASE ModelPageItem)
        endif()
    endif()

    # --- Dynamic Library Linking for TKMesh (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKMESH_SHARED_LIB_RELEASE NAMES TKMesh PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKMESH_SHARED_LIB_RELEASE)
        set(TKMESH_FINAL_LIB_RELEASE ${TKMESH_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKMESH_STATIC_LIB_RELEASE NAMES libTKMesh.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKMESH_STATIC_LIB_RELEASE)
            set(TKMESH_FINAL_LIB_RELEASE ${TKMESH_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKMESH_FINAL_LIB_RELEASE TKMesh)
        endif()
    endif()

    # --- Dynamic Library Linking for TKernel (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKERNEL_SHARED_LIB_RELEASE NAMES TKernel PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKERNEL_SHARED_LIB_RELEASE)
        set(TKERNEL_FINAL_LIB_RELEASE ${TKERNEL_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKERNEL_STATIC_LIB_RELEASE NAMES libTKernel.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKERNEL_STATIC_LIB_RELEASE)
            set(TKERNEL_FINAL_LIB_RELEASE ${TKERNEL_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKERNEL_FINAL_LIB_RELEASE TKernel)
        endif()
    endif()

    # --- Dynamic Library Linking for TKXCAF (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKXCAF_SHARED_LIB_RELEASE NAMES TKXCAF PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKXCAF_SHARED_LIB_RELEASE)
        set(TKXCAF_FINAL_LIB_RELEASE ${TKXCAF_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKXCAF_STATIC_LIB_RELEASE NAMES libTKXCAF.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKXCAF_STATIC_LIB_RELEASE)
            set(TKXCAF_FINAL_LIB_RELEASE ${TKXCAF_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKXCAF_FINAL_LIB_RELEASE TKXCAF)
        endif()
    endif()

    # --- Dynamic Library Linking for ServiceLib (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(SERVICELIB_SHARED_LIB_RELEASE NAMES ServiceLib PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(SERVICELIB_SHARED_LIB_RELEASE)
        set(SERVICELIB_FINAL_LIB_RELEASE ${SERVICELIB_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(SERVICELIB_STATIC_LIB_RELEASE NAMES libServiceLib.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(SERVICELIB_STATIC_LIB_RELEASE)
            set(SERVICELIB_FINAL_LIB_RELEASE ${SERVICELIB_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(SERVICELIB_FINAL_LIB_RELEASE ServiceLib)
        endif()
    endif()

    # --- Dynamic Library Linking for TKBRep (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKBREP_SHARED_LIB_RELEASE NAMES TKBRep PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKBREP_SHARED_LIB_RELEASE)
        set(TKBREP_FINAL_LIB_RELEASE ${TKBREP_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKBREP_STATIC_LIB_RELEASE NAMES libTKBRep.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKBREP_STATIC_LIB_RELEASE)
            set(TKBREP_FINAL_LIB_RELEASE ${TKBREP_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKBREP_FINAL_LIB_RELEASE TKBRep)
        endif()
    endif()

    # --- Dynamic Library Linking for TKXSBase (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKXSBASE_SHARED_LIB_RELEASE NAMES TKXSBase PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKXSBASE_SHARED_LIB_RELEASE)
        set(TKXSBASE_FINAL_LIB_RELEASE ${TKXSBASE_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKXSBASE_STATIC_LIB_RELEASE NAMES libTKXSBase.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKXSBASE_STATIC_LIB_RELEASE)
            set(TKXSBASE_FINAL_LIB_RELEASE ${TKXSBASE_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKXSBASE_FINAL_LIB_RELEASE TKXSBase)
        endif()
    endif()

    # --- Dynamic Library Linking for CommonGUIDLL (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(COMMONGUIDLL_SHARED_LIB_RELEASE NAMES CommonGUIDLL PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(COMMONGUIDLL_SHARED_LIB_RELEASE)
        set(COMMONGUIDLL_FINAL_LIB_RELEASE ${COMMONGUIDLL_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(COMMONGUIDLL_STATIC_LIB_RELEASE NAMES libCommonGUIDLL.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(COMMONGUIDLL_STATIC_LIB_RELEASE)
            set(COMMONGUIDLL_FINAL_LIB_RELEASE ${COMMONGUIDLL_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(COMMONGUIDLL_FINAL_LIB_RELEASE CommonGUIDLL)
        endif()
    endif()

    # --- Dynamic Library Linking for TKG3d (Release) ---
    # 1. First, search for the shared library (.so)
    find_library(TKG3D_SHARED_LIB_RELEASE NAMES TKG3d PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
    if(TKG3D_SHARED_LIB_RELEASE)
        set(TKG3D_FINAL_LIB_RELEASE ${TKG3D_SHARED_LIB_RELEASE})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(TKG3D_STATIC_LIB_RELEASE NAMES libTKG3d.a PATHS "$(OCCT)/win64/vc14/lib" "../../Lib/Release")
        if(TKG3D_STATIC_LIB_RELEASE)
            set(TKG3D_FINAL_LIB_RELEASE ${TKG3D_STATIC_LIB_RELEASE})
        else()
            # Fallback if not found (e.g. system library)
            set(TKG3D_FINAL_LIB_RELEASE TKG3d)
        endif()
    endif()

    target_link_libraries(${PROJECT_NAME} PRIVATE
        $<$<CONFIG:Release>:-Wl,--start-group>
        $<$<CONFIG:Release>:${COMPONENT_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKMATH_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${EDITPASSWORDONCONTROL_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKCDF_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKDESTEP_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKLCAF_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKCAF_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKG2D_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKGEOMBASE_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKTOPALGO_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${SERVICEFORALGORITHM_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKGEOMALGO_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${MODELPAGEITEM_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKMESH_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKERNEL_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKXCAF_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${SERVICELIB_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKBREP_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKXSBASE_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${COMMONGUIDLL_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:${TKG3D_FINAL_LIB_RELEASE}>
        $<$<CONFIG:Release>:-Wl,--end-group>
    )
endif()

if(MSVC)
endif()

# --- End of Release ---

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Sql
    Qt6::Widgets
    Qt6::Core5Compat
    Qt6::Gui
    Qt6::Network
)

# === Additional Custom Settings ===

target_include_directories(${PROJECT_NAME} PRIVATE
    "$ENV{HOME}/OpenAA-OtherLibrary/OpenXLSX/OpenXLSX/OpenXLSX"
    "$ENV{HOME}/OpenAA-OtherLibrary/OpenXLSX/OpenXLSX/build/OpenXLSX/"
    "x64/Release/qt"
    "x64/Release/qt/uic"
)

target_link_directories(${PROJECT_NAME} PRIVATE
    "/usr/local/lib/"
    "$ENV{HOME}/OpenAA-OtherLibrary/PDF/xpdf-4.06/"
    "$ENV{HOME}/OpenAA6/Lib/Release"
)

target_compile_options(${PROJECT_NAME} PRIVATE
    -ffunction-sections -fdata-sections
    -fsigned-char
)

target_link_options(${PROJECT_NAME} PRIVATE
    "-Wl,--no-undefined"
    "-Wl,--gc-sections"
)

    # --- Dynamic Library Linking for ForWindows ---
    # 1. First, search for the shared library (.so)
    find_library(FORWINDOWS_SHARED_LIB NAMES ForWindows PATHS "/usr/local/lib/" "$ENV{HOME}/OpenAA-OtherLibrary/PDF/xpdf-4.06/" "$ENV{HOME}/OpenAA6/Lib/Release")

    if(FORWINDOWS_SHARED_LIB)
        message(STATUS "Found Shared Library: ${FORWINDOWS_SHARED_LIB}")
        target_link_libraries(${PROJECT_NAME} PRIVATE ${FORWINDOWS_SHARED_LIB})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(FORWINDOWS_STATIC_LIB NAMES libForWindows.a PATHS "/usr/local/lib/" "$ENV{HOME}/OpenAA-OtherLibrary/PDF/xpdf-4.06/" "$ENV{HOME}/OpenAA6/Lib/Release")
        if(FORWINDOWS_STATIC_LIB)
            message(STATUS "Found Static Library: ${FORWINDOWS_STATIC_LIB}")
            target_link_libraries(${PROJECT_NAME} PRIVATE ${FORWINDOWS_STATIC_LIB})
        else()
            message(WARNING "Library ForWindows not found!")
        endif()
    endif()

    # --- Dynamic Library Linking for NetworkDrive ---
    # 1. First, search for the shared library (.so)
    find_library(NETWORKDRIVE_SHARED_LIB NAMES NetworkDrive PATHS "${CMAKE_CURRENT_SOURCE_DIR}/.." "${CMAKE_CURRENT_SOURCE_DIR}/../.." "${CMAKE_CURRENT_SOURCE_DIR}/../../.." "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." NO_DEFAULT_PATH)

    if(NETWORKDRIVE_SHARED_LIB)
        message(STATUS "Found Shared Library: ${NETWORKDRIVE_SHARED_LIB}")
        target_link_libraries(${PROJECT_NAME} PRIVATE ${NETWORKDRIVE_SHARED_LIB})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(NETWORKDRIVE_STATIC_LIB NAMES libNetworkDrive.a PATHS "${CMAKE_CURRENT_SOURCE_DIR}/.." "${CMAKE_CURRENT_SOURCE_DIR}/../.." "${CMAKE_CURRENT_SOURCE_DIR}/../../.." "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." NO_DEFAULT_PATH)
        if(NETWORKDRIVE_STATIC_LIB)
            message(STATUS "Found Static Library: ${NETWORKDRIVE_STATIC_LIB}")
            target_link_libraries(${PROJECT_NAME} PRIVATE ${NETWORKDRIVE_STATIC_LIB})
        else()
            message(WARNING "Library NetworkDrive not found!")
        endif()
    endif()

    # --- Dynamic Library Linking for png16 ---
    # 1. First, search for the shared library (.so)
    find_library(PNG16_SHARED_LIB NAMES png16 PATHS "/usr/local/lib/" "$ENV{HOME}/OpenAA-OtherLibrary/PDF/xpdf-4.06/" "$ENV{HOME}/OpenAA6/Lib/Release")

    if(PNG16_SHARED_LIB)
        message(STATUS "Found Shared Library: ${PNG16_SHARED_LIB}")
        target_link_libraries(${PROJECT_NAME} PRIVATE ${PNG16_SHARED_LIB})
    else()
        # 2. If not found, search for the static library (.a)
        find_library(PNG16_STATIC_LIB NAMES libpng16.a PATHS "/usr/local/lib/" "$ENV{HOME}/OpenAA-OtherLibrary/PDF/xpdf-4.06/" "$ENV{HOME}/OpenAA6/Lib/Release")
        if(PNG16_STATIC_LIB)
            message(STATUS "Found Static Library: ${PNG16_STATIC_LIB}")
            target_link_libraries(${PROJECT_NAME} PRIVATE ${PNG16_STATIC_LIB})
        else()
            message(WARNING "Library png16 not found!")
        endif()
    endif()

# Link OpenMP
target_link_libraries(${PROJECT_NAME} PRIVATE OpenMP::OpenMP_CXX)


# =========================================================================
# WARNING: The following MSBuild macros were not resolved during conversion:
#   $(OCCT)
# Please define them in CMake or add them to the macro replacements list.
# =========================================================================
