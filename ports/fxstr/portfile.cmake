# Pinned to the v1.5.0 release commit; bump REF/SHA512 together when releasing.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO 0329-at/fxstr
    REF f61874f1e5849fef18b344f0f5fb7ef844c470a9
    SHA512 9d2cdaee49f53209fca62a829fd9f81292ad2d0611c91cb55f9b9f8219bd5999c3dffb87868d3e30ad77e63024f8a8eb13a0e5f2f6b1c9acf87426b6d69e78b1
    HEAD_REF main
)

file(INSTALL "${SOURCE_PATH}/include/fixed_string.hpp" DESTINATION "${CURRENT_PACKAGES_DIR}/include")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
