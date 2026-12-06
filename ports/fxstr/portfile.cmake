# Pinned to the v1.0.1 release commit; bump REF/SHA512 together when releasing.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO 0329-at/fxstr
    REF de20f49c2ad185cd9123ede9cb2d200fd766d8a7
    SHA512 5b0282a27d0a6a059f440735ee7ada82ba4bf887a2875542362cdc96d89a195eb568f6e3b169efae5e31945ee4cccc6bdc4f4d37f8f63ec4591dc84cf0ac9a5d
    HEAD_REF main
)

file(INSTALL "${SOURCE_PATH}/include/fixed_string.hpp" DESTINATION "${CURRENT_PACKAGES_DIR}/include")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
