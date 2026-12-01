#include <gtest/gtest.h>
#include <cstdint>
#include <cstring>
#include "gw/editor/model/field_value.hpp"

using namespace gw::editor;
using gw::FieldType;

namespace {

template <typename T>
T parsed(FieldType type, const char* text) {
    const auto bytes = parse_field_value(type, text);
    EXPECT_TRUE(bytes.has_value()) << text;
    T value{};
    if (bytes) {
        EXPECT_EQ(bytes->size(), sizeof(T));
        std::memcpy(&value, bytes->data(), sizeof(T));
    }
    return value;
}

} // namespace

TEST(FieldValue, ParsesEveryEditableType) {
    EXPECT_EQ(parsed<int32_t>(FieldType::I32, "-42"), -42);
    EXPECT_EQ(parsed<uint32_t>(FieldType::U32, "4294967295"), 4294967295u);
    EXPECT_FLOAT_EQ(parsed<float>(FieldType::F32, "1.5"), 1.5f);
    EXPECT_DOUBLE_EQ(parsed<double>(FieldType::F64, "-2.25"), -2.25);
    EXPECT_TRUE(parsed<bool>(FieldType::Bool, "true"));
    EXPECT_FALSE(parsed<bool>(FieldType::Bool, "false"));
}

TEST(FieldValue, IgnoresSurroundingSpaces) {
    EXPECT_EQ(parsed<int32_t>(FieldType::I32, "  7\t"), 7);
}

TEST(FieldValue, RejectsEmptyAndPartialText) {
    for (const char* text : {"", "   ", "abc", "12abc", "1 2", "1,5", "--1"}) {
        EXPECT_FALSE(parse_field_value(FieldType::I32, text).has_value()) << text;
        EXPECT_FALSE(parse_field_value(FieldType::F32, text).has_value()) << text;
    }
}

TEST(FieldValue, RejectsOutOfRangeAndWrongKindOfNumbers) {
    EXPECT_FALSE(parse_field_value(FieldType::I32, "2147483648").has_value());
    EXPECT_FALSE(parse_field_value(FieldType::I32, "1.5").has_value());
    EXPECT_FALSE(parse_field_value(FieldType::U32, "-1").has_value());
    EXPECT_FALSE(parse_field_value(FieldType::U32, "4294967296").has_value());
    EXPECT_FALSE(parse_field_value(FieldType::F32, "1e100").has_value());
}

TEST(FieldValue, RejectsNonFiniteNumbers) {
    for (const char* text : {"nan", "inf", "-inf", "infinity"}) {
        EXPECT_FALSE(parse_field_value(FieldType::F32, text).has_value()) << text;
        EXPECT_FALSE(parse_field_value(FieldType::F64, text).has_value()) << text;
    }
}

TEST(FieldValue, RejectsLooseBooleans) {
    for (const char* text : {"1", "0", "yes", "True", ""}) {
        EXPECT_FALSE(parse_field_value(FieldType::Bool, text).has_value()) << text;
    }
}

TEST(FieldValue, EntityReferencesAreReadOnly) {
    EXPECT_FALSE(is_editable(FieldType::Entity));
    EXPECT_FALSE(parse_field_value(FieldType::Entity, "1").has_value());
}

TEST(FieldValue, EditTextRoundTripsSmallFloatsExactly) {
    const float original = 1.0e-8f;
    std::byte storage[sizeof(float)];
    std::memcpy(storage, &original, sizeof(float));
    const std::string text = field_edit_text(FieldType::F32, storage);
    EXPECT_EQ(parsed<float>(FieldType::F32, text.c_str()), original);
}
