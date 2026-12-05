# Pinned to the v1.2.0 release commit; bump REF/SHA512 together when releasing.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO 0329-at/fxstr
    REF c18b82c7bad4f9578444048330ec75e1a6f22564
    SHA512 e0a97a7e82aacd49a19ede2ddfe1373ce4f1464271f5cf46077a0f7ea4638ce7d7296184df66cc62a14c4c53bc4b34a31fbbf8c914650a24c88beaa3b3ae3d33
    HEAD_REF main
)

file(INSTALL "${SOURCE_PATH}/include/fixed_string.hpp" DESTINATION "${CURRENT_PACKAGES_DIR}/include")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
