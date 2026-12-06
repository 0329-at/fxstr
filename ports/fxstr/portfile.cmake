# Pinned to the v1.0.1 release commit; bump REF/SHA512 together when releasing.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO 0329-at/fxstr
    REF 81d18017446c99cb2b2f05c84f4ea63ed1201b98
    SHA512 f2c33e0d3247b65df12cad6b6d81f119930e94235e04b50df6b290541a242d097d7e414b8a965cef2ec3a04f9c1f0c3e8bf5dc7559d441399f6d329c44122a13
    HEAD_REF main
)

file(INSTALL "${SOURCE_PATH}/include/fixed_string.hpp" DESTINATION "${CURRENT_PACKAGES_DIR}/include")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
