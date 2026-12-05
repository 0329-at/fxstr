# Pinned to the v1.0.0 release commit; bump REF/SHA512 together when releasing.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO 0329-at/fxstr
    REF d7cd71e12cd823e2bab9563a1e2414a4af69c09c
    SHA512 7fc49617f399655a8b0b2efae8a49e3315a6145d6b3ca370c4dc0e387b60dcca95a377ca22690ad3558c9dea21c610ad3ba33a902746f6c2a4b2c48e2931a247
    HEAD_REF main
)

file(INSTALL "${SOURCE_PATH}/include/fixed_string.hpp" DESTINATION "${CURRENT_PACKAGES_DIR}/include")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
