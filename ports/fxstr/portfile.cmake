# Pinned to the v1.3.0 release commit; bump REF/SHA512 together when releasing.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO 0329-at/fxstr
    REF 8ff4e45cf17e5e918467537aa927c2e22bdd1e3e
    SHA512 869c6bac60839475fb8a0b0a8b78d3c95d5ed7b69e7dea76303c4b9bf98e581f3da82cf4a15d37121456929c790ab9b6da0a8b2898c87640435e6c0c9a0ac5cc
    HEAD_REF main
)

file(INSTALL "${SOURCE_PATH}/include/fixed_string.hpp" DESTINATION "${CURRENT_PACKAGES_DIR}/include")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
