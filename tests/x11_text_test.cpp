/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   December 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

#include "platform/linux/x11/x11_text.h"

#include <gtest/gtest.h>

#include <string>

namespace vne::xwin {
namespace {

TEST(X11TextTest, EveryLatin1CharacterRoundTrips) {
    std::string latin1;
    for (int code = 1; code <= 0xFF; ++code) {
        latin1.push_back(static_cast<char>(code));
    }
    EXPECT_EQ(latin1FromUtf8(utf8FromLatin1(latin1)), latin1);
}

TEST(X11TextTest, HighCharactersBecomeTwoBytes) {
    EXPECT_EQ(utf8FromLatin1("a\xE9\xFF"), "a\xC3\xA9\xC3\xBF");
}

TEST(X11TextTest, CharactersOutsideLatin1BecomeOneQuestionMarkEach) {
    EXPECT_EQ(latin1FromUtf8("a\xE2\x82\xAC"
                             "b"),
              "a?b");                                                     // euro sign, three bytes
    EXPECT_EQ(latin1FromUtf8("\xF0\x9F\x98\x80\xF0\x9F\x98\x80"), "??");  // two emoji, four bytes each
    EXPECT_EQ(latin1FromUtf8("\xC4\x80"), "?");                           // first character above U+00FF
}

TEST(X11TextTest, BrokenSequencesAreReplacedAndDoNotSwallowText) {
    EXPECT_EQ(latin1FromUtf8("\xC3"), "?");
    EXPECT_EQ(latin1FromUtf8("\xC3"
                             "ab"),
              "?ab");
    EXPECT_EQ(latin1FromUtf8("\xE2\x82"), "?");
    EXPECT_TRUE(latin1FromUtf8("").empty());
}

}  // namespace
}  // namespace vne::xwin
