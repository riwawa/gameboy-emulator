file(GLOB GB_SRCS "${CMAKE_CURRENT_LIST_DIR}/../../../../src/*.c")

# IRAM: -DGB_IRAM=1 poe o codigo do core na IRAM (linker.lf: "* (noflash)"). Desligado por
# padrao: medido, 37,123 ms (IRAM) contra 37,140 ms (flash+cache), e custa ~17 KB de IRAM.
if(GB_IRAM STREQUAL "1")
    set(GB_LDF LDFRAGMENTS "${CMAKE_CURRENT_LIST_DIR}/linker.lf")
else()
    set(GB_LDF "")
endif()

idf_component_register(SRCS ${GB_SRCS}
                       INCLUDE_DIRS "../../../../include"
                       ${GB_LDF})
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wdouble-promotion -Wno-error=double-promotion
    -Wno-error=misleading-indentation)

# Sondas de ccount: ligadas por padrao. Para medir sem elas: idf.py -DGB_NOPROF=1 ...
if(NOT GB_NOPROF)
    target_compile_definitions(${COMPONENT_LIB} PUBLIC GB_PROFILE)
endif()

# -DGB_MIX_EMIT=1: liga APU_MIX_AT_EMIT (mixagem 1x por amostra de saida; altera o audio).
if(GB_MIX_EMIT STREQUAL "1")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APU_MIX_AT_EMIT)
endif()
