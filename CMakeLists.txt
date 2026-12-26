cmake_minimum_required(VERSION 3.20)
project(havenot LANGUAGES C)

# A plain C shared object loaded with ctypes. No dependency on libpython.
set(OPENSSL_USE_STATIC_LIBS TRUE)
find_package(OpenSSL 3 REQUIRED COMPONENTS Crypto)
set(core vendor/readstat/src)
file(GLOB common CONFIGURE_DEPENDS "${core}/*.c")
add_library(_havenot SHARED
    native/batches.c ${common}
    ${core}/sas/readstat_sas.c
    ${core}/sas/readstat_sas7bdat_read.c
    ${core}/sas/readstat_sas7bdat_crypto.c
    ${core}/sas/readstat_sas_rdc.c
    ${core}/sas/readstat_sas_rle.c)
set_target_properties(_havenot PROPERTIES PREFIX "" C_STANDARD 11
    C_STANDARD_REQUIRED YES C_VISIBILITY_PRESET hidden)
target_include_directories(_havenot PRIVATE ${core})
target_compile_definitions(_havenot PRIVATE HAVE_SAS7BDAT_CRYPTO=1
    HN_PYTHON=1 HN_UTF8_ONLY=1 _FILE_OFFSET_BITS=64)
target_link_libraries(_havenot PRIVATE OpenSSL::Crypto)
if(MINGW)
    target_link_options(_havenot PRIVATE -static-libgcc)
endif()
if(WIN32)
    target_compile_definitions(_havenot PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(_havenot PRIVATE ws2_32 crypt32 bcrypt advapi32 user32)
elseif(APPLE)
    target_link_options(_havenot PRIVATE "LINKER:-exported_symbol,_hn_read")
else()
    target_link_options(_havenot PRIVATE "LINKER:--exclude-libs,ALL" "LINKER:-z,defs")
    target_link_libraries(_havenot PRIVATE m)
endif()
install(TARGETS _havenot LIBRARY DESTINATION havenot RUNTIME DESTINATION havenot)
