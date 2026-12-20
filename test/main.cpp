// SPDX-License-Identifier: LicenseRef-MITNC-1.0
// Copyright (c) 2026 0329-at
//
/// @file main.cpp
/// @brief Entry point for the GoogleTest suite.

#include <gtest/gtest.h>

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
