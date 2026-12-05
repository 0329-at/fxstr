# Pinned to the v1.4.0 release commit; bump REF/SHA512 together when releasing.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO 0329-at/fxstr
    REF ce640ecbbbb8ceb03528a24a84d54aec3b3bd7d9
    SHA512 2ad2cde9981c815e659e71b055aaa52723e07dc45d1a6896fcac2a89256723efdd1dd899d04db5760e10de7e8fe2a9d8a2ef1872a9cd8c59bb0b000783b165f4
    HEAD_REF main
)

file(INSTALL "${SOURCE_PATH}/include/fixed_string.hpp" DESTINATION "${CURRENT_PACKAGES_DIR}/include")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
