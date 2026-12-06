// gtest/gtest.h on XCTest
//
// A minimal GoogleTest-compatible header so that the original GoogleTest unit tests of IABLib
// (tests/GoogleTest_Unit_Tests) build and run as XCTest tests, without GoogleTest itself.
// GTestXCTestBridge.mm turns every registered test into one XCTest test method and reports
// failures as XCTest issues, with file and line.
//
// Supported, as used by these tests:
//   TEST, TEST_F, TEST_P with INSTANTIATE_TEST_CASE_P / INSTANTIATE_TEST_SUITE_P and ::testing::Values,
//   ::testing::Test (SetUp, TearDown), ::testing::TestWithParam (GetParam),
//   EXPECT_ / ASSERT_ with EQ, NE, LT, LE, GT, GE, TRUE, FALSE, FLOAT_EQ, DOUBLE_EQ, NEAR, THROW,
//   NO_THROW, ANY_THROW, and a streamed message after any of them (EXPECT_EQ(a, b) << "text").
// Not supported: death tests, typed tests, SetUpTestCase / TearDownTestCase (not called),
//   SCOPED_TRACE, matchers. INSTANTIATE_TEST_CASE_P must come after the TEST_P it instantiates
//   in the same file (static initialisation order).

#ifndef GTEST_XCTEST_SHIM_GTEST_H
#define GTEST_XCTEST_SHIM_GTEST_H

// Standard headers that GoogleTest includes, and that tests written for it may rely on.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <ostream>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace testing
{
    class Test
    {
    public:
        virtual ~Test() {}
        virtual void SetUp() {}
        virtual void TearDown() {}
        virtual void TestBody() = 0;
    };

    template <typename T>
    class WithParamInterface
    {
    public:
        typedef T ParamType;
        virtual ~WithParamInterface() {}

        const T& GetParam() const { return *CurrentParam(); }

        // The parameter of the running test; set by the instantiation around each run.
        static const T*& CurrentParam()
        {
            static const T* current = nullptr;
            return current;
        }
    };

    template <typename T>
    class TestWithParam : public Test, public WithParamInterface<T>
    {
    };

    // Message streamed after an assertion: EXPECT_EQ(a, b) << "context";
    class Message
    {
    public:
        Message() {}
        Message(const Message& other) { stream_ << other.str(); }

        template <typename T>
        Message& operator<<(const T& value)
        {
            stream_ << value;
            return *this;
        }

        Message& operator<<(std::ostream& (*manipulator)(std::ostream&))
        {
            stream_ << manipulator;
            return *this;
        }

        std::string str() const { return stream_.str(); }

    private:
        std::ostringstream stream_;
    };

    namespace internal
    {
        struct TestRecord
        {
            std::string suite;
            std::string name;
            std::function<void()> run;
            std::string file; // source file that defines the test (__FILE__), used to select tests
        };

        inline std::vector<TestRecord>& Registry()
        {
            static std::vector<TestRecord> registry;
            return registry;
        }

        // Defined in GTestXCTestBridge.mm: records an XCTest issue on the running test.
        void ReportFailure(const char* file, int line, const std::string& message);

        inline bool RegisterTest(const char* file, const char* suite, const char* name, std::function<void()> run)
        {
            Registry().push_back(TestRecord{ suite, name, run, file });
            return true;
        }

        inline void RunTestObject(Test* test)
        {
            std::unique_ptr<Test> owned(test);
            owned->SetUp();
            owned->TestBody();
            owned->TearDown();
        }

        // ---- Parameterised tests

        template <class Fixture>
        std::vector<std::pair<std::string, std::function<Test*()> > >& ParamTests()
        {
            static std::vector<std::pair<std::string, std::function<Test*()> > > tests;
            return tests;
        }

        template <class Fixture>
        bool RegisterParamTest(const char* name, std::function<Test*()> factory)
        {
            ParamTests<Fixture>().push_back(std::make_pair(std::string(name), factory));
            return true;
        }

        template <typename... Ts>
        struct ValueArray
        {
            std::tuple<Ts...> values;

            template <typename P>
            std::vector<P> To() const
            {
                std::vector<P> out;
                std::apply([&out](const Ts&... value) { (out.push_back(static_cast<P>(value)), ...); }, values);
                return out;
            }
        };

        template <class Fixture, typename Generator>
        bool InstantiateParamTests(const char* file, const char* prefix, const char* fixtureName, const Generator& generator)
        {
            typedef typename Fixture::ParamType ParamType;
            std::shared_ptr<std::vector<ParamType> > params =
                std::make_shared<std::vector<ParamType> >(generator.template To<ParamType>());

            const std::string suite = std::string(prefix) + "_" + fixtureName;
            for (const auto& test : ParamTests<Fixture>())
            {
                for (size_t i = 0; i < params->size(); i++)
                {
                    std::function<Test*()> factory = test.second;
                    const std::string name = test.first + "_" + std::to_string(i);
                    RegisterTest(file, suite.c_str(), name.c_str(), [params, i, factory]() {
                        Fixture::CurrentParam() = &(*params)[i];
                        RunTestObject(factory());
                        Fixture::CurrentParam() = nullptr;
                    });
                }
            }
            return true;
        }

        // ---- Assertion results and value printing

        struct AssertionResult
        {
            bool ok;
            std::string message;
            explicit operator bool() const { return ok; }
        };

        inline AssertionResult Success() { return AssertionResult{ true, std::string() }; }
        inline AssertionResult Failure(const std::string& message) { return AssertionResult{ false, message }; }

        template <typename T, typename = void>
        struct IsStreamable : std::false_type
        {
        };

        template <typename T>
        struct IsStreamable<T, decltype(void(std::declval<std::ostream&>() << std::declval<const T&>()))> : std::true_type
        {
        };

        template <typename T>
        std::string PrintValue(const T& value)
        {
            if constexpr (std::is_same<T, uint8_t>::value || std::is_same<T, int8_t>::value)
            {
                return std::to_string(static_cast<int>(value));
            }
            else if constexpr (std::is_enum<T>::value)
            {
                return std::to_string(static_cast<long long>(value));
            }
            else if constexpr (IsStreamable<T>::value)
            {
                std::ostringstream stream;
                stream.precision(9);
                stream << value;
                return stream.str();
            }
            else
            {
                return "<value of " + std::to_string(sizeof(T)) + " bytes>";
            }
        }

        template <typename A, typename B>
        std::string Comparison(const char* expressionA, const char* expressionB, const char* op, const A& a, const B& b)
        {
            return std::string("Expected: (") + expressionA + ") " + op + " (" + expressionB + "), actual: "
                + PrintValue(a) + " vs " + PrintValue(b);
        }

#define GTEST_SHIM_DEFINE_COMPARISON_(helper, op)                                                       \
        template <typename A, typename B>                                                               \
        AssertionResult helper(const char* expressionA, const char* expressionB, const A& a, const B& b) \
        {                                                                                               \
            if (a op b)                                                                                 \
            {                                                                                           \
                return Success();                                                                       \
            }                                                                                           \
            return Failure(Comparison(expressionA, expressionB, #op, a, b));                            \
        }

        GTEST_SHIM_DEFINE_COMPARISON_(CmpHelperEQ, ==)
        GTEST_SHIM_DEFINE_COMPARISON_(CmpHelperNE, !=)
        GTEST_SHIM_DEFINE_COMPARISON_(CmpHelperLT, <)
        GTEST_SHIM_DEFINE_COMPARISON_(CmpHelperLE, <=)
        GTEST_SHIM_DEFINE_COMPARISON_(CmpHelperGT, >)
        GTEST_SHIM_DEFINE_COMPARISON_(CmpHelperGE, >=)

#undef GTEST_SHIM_DEFINE_COMPARISON_

        // EXPECT_EQ(NULL, pointer) and EXPECT_NE(NULL, pointer): NULL is an integer on this platform.
        template <typename B>
        AssertionResult CmpHelperEQ(const char* expressionA, const char* expressionB, long a, B* b)
        {
            if ((a == 0) && (b == nullptr))
            {
                return Success();
            }
            return Failure(std::string("Expected: (") + expressionA + ") == (" + expressionB + "), actual: "
                + std::to_string(a) + " vs a non-null pointer");
        }

        template <typename B>
        AssertionResult CmpHelperNE(const char* expressionA, const char* expressionB, long a, B* b)
        {
            if (!((a == 0) && (b == nullptr)))
            {
                return Success();
            }
            return Failure(std::string("Expected: (") + expressionA + ") != (" + expressionB + "), actual: both null");
        }

        inline AssertionResult BoolCheck(bool value, const char* expression, bool expected)
        {
            if (value == expected)
            {
                return Success();
            }
            return Failure(std::string("Value of: ") + expression + "\n  Actual: " + (value ? "true" : "false")
                + "\nExpected: " + (expected ? "true" : "false"));
        }

        // Floating point equality within 4 units in the last place, as GoogleTest does.
        template <typename Float, typename Bits>
        bool AlmostEqualUlps(Float a, Float b)
        {
            if (std::isnan(a) || std::isnan(b))
            {
                return false;
            }
            Bits bitsA;
            Bits bitsB;
            std::memcpy(&bitsA, &a, sizeof(a));
            std::memcpy(&bitsB, &b, sizeof(b));
            const Bits signBit = static_cast<Bits>(1) << (8 * sizeof(Bits) - 1);
            const Bits biasedA = (bitsA & signBit) ? (~bitsA + 1) : (bitsA | signBit);
            const Bits biasedB = (bitsB & signBit) ? (~bitsB + 1) : (bitsB | signBit);
            const Bits distance = (biasedA >= biasedB) ? (biasedA - biasedB) : (biasedB - biasedA);
            return distance <= 4;
        }

        inline AssertionResult CmpHelperFloatEQ(const char* expressionA, const char* expressionB, float a, float b)
        {
            if (AlmostEqualUlps<float, uint32_t>(a, b))
            {
                return Success();
            }
            return Failure(Comparison(expressionA, expressionB, "== (4 ULPs)", a, b));
        }

        inline AssertionResult CmpHelperDoubleEQ(const char* expressionA, const char* expressionB, double a, double b)
        {
            if (AlmostEqualUlps<double, uint64_t>(a, b))
            {
                return Success();
            }
            return Failure(Comparison(expressionA, expressionB, "== (4 ULPs)", a, b));
        }

        inline AssertionResult CmpHelperNear(const char* expressionA, const char* expressionB, const char* expressionError,
                                             double a, double b, double absError)
        {
            if (std::fabs(a - b) <= absError)
            {
                return Success();
            }
            return Failure(std::string("The difference between ") + expressionA + " and " + expressionB + " is "
                + PrintValue(std::fabs(a - b)) + ", which exceeds " + expressionError + " (" + PrintValue(absError)
                + "): " + PrintValue(a) + " vs " + PrintValue(b));
        }

        template <typename Exception, typename Statement>
        AssertionResult ThrowCheck(Statement statement, const char* statementText, const char* exceptionText)
        {
            try
            {
                statement();
            }
            catch (const Exception&)
            {
                return Success();
            }
            catch (...)
            {
                return Failure(std::string("Expected: ") + statementText + " throws an exception of type "
                    + exceptionText + ".\n  Actual: it throws a different type.");
            }
            return Failure(std::string("Expected: ") + statementText + " throws an exception of type "
                + exceptionText + ".\n  Actual: it throws nothing.");
        }

        template <typename Statement>
        AssertionResult NoThrowCheck(Statement statement, const char* statementText)
        {
            try
            {
                statement();
            }
            catch (...)
            {
                return Failure(std::string("Expected: ") + statementText + " doesn't throw an exception.\n  Actual: it throws.");
            }
            return Success();
        }

        template <typename Statement>
        AssertionResult AnyThrowCheck(Statement statement, const char* statementText)
        {
            try
            {
                statement();
            }
            catch (...)
            {
                return Success();
            }
            return Failure(std::string("Expected: ") + statementText + " throws an exception.\n  Actual: it doesn't.");
        }

        // Reports the failure when a Message is assigned to it, so that "<< text" can follow an assertion.
        struct AssertHelper
        {
            const char* file;
            int line;
            std::string message;

            void operator=(const Message& extra) const
            {
                std::string full = message;
                const std::string text = extra.str();
                if (!text.empty())
                {
                    full += "\n" + text;
                }
                ReportFailure(file, line, full);
            }
        };
    } // namespace internal

    template <typename... Ts>
    internal::ValueArray<Ts...> Values(Ts... values)
    {
        return internal::ValueArray<Ts...>{ std::make_tuple(values...) };
    }
} // namespace testing

// ---- Test definition

#define GTEST_SHIM_CLASS_(suite, name) suite##_##name##_Test

// The generated class is in an unnamed namespace: tests that were separate executables upstream
// may share a suite and test name.
#define GTEST_SHIM_TEST_(suite, name, parent)                                                       \
    namespace                                                                                       \
    {                                                                                               \
        class GTEST_SHIM_CLASS_(suite, name) : public parent                                        \
        {                                                                                           \
        public:                                                                                     \
            void TestBody() override;                                                               \
        };                                                                                          \
        __attribute__((unused)) const bool suite##_##name##_registered =                            \
            ::testing::internal::RegisterTest(__FILE__, #suite, #name, []() {                       \
                ::testing::internal::RunTestObject(new GTEST_SHIM_CLASS_(suite, name)());           \
            });                                                                                     \
    }                                                                                               \
    void GTEST_SHIM_CLASS_(suite, name)::TestBody()

#define TEST(suite, name) GTEST_SHIM_TEST_(suite, name, ::testing::Test)
#define TEST_F(fixture, name) GTEST_SHIM_TEST_(fixture, name, fixture)

#define TEST_P(fixture, name)                                                                       \
    namespace                                                                                       \
    {                                                                                               \
        class GTEST_SHIM_CLASS_(fixture, name) : public fixture                                     \
        {                                                                                           \
        public:                                                                                     \
            void TestBody() override;                                                               \
        };                                                                                          \
        __attribute__((unused)) const bool fixture##_##name##_registered =                          \
            ::testing::internal::RegisterParamTest<fixture>(#name, []() -> ::testing::Test* {       \
                return new GTEST_SHIM_CLASS_(fixture, name)();                                      \
            });                                                                                     \
    }                                                                                               \
    void GTEST_SHIM_CLASS_(fixture, name)::TestBody()

#define INSTANTIATE_TEST_CASE_P(prefix, fixture, ...)                                               \
    namespace                                                                                       \
    {                                                                                               \
        __attribute__((unused)) const bool prefix##_##fixture##_instantiated =                      \
            ::testing::internal::InstantiateParamTests<fixture>(__FILE__, #prefix, #fixture,        \
                                                            __VA_ARGS__);                           \
    }

#define INSTANTIATE_TEST_SUITE_P INSTANTIATE_TEST_CASE_P

// ---- Assertions

#define GTEST_SHIM_BLOCKER_ \
    switch (0)              \
    case 0:                 \
    default:

#define GTEST_SHIM_NONFATAL_(result)                                                                      \
    GTEST_SHIM_BLOCKER_                                                                                   \
    if (const ::testing::internal::AssertionResult gtest_shim_result = (result))                          \
        ;                                                                                                 \
    else                                                                                                  \
        ::testing::internal::AssertHelper{ __FILE__, __LINE__, gtest_shim_result.message } = ::testing::Message()

#define GTEST_SHIM_FATAL_(result)                                                                         \
    GTEST_SHIM_BLOCKER_                                                                                   \
    if (const ::testing::internal::AssertionResult gtest_shim_result = (result))                          \
        ;                                                                                                 \
    else                                                                                                  \
        return ::testing::internal::AssertHelper{ __FILE__, __LINE__, gtest_shim_result.message } = ::testing::Message()

#define EXPECT_EQ(a, b) GTEST_SHIM_NONFATAL_(::testing::internal::CmpHelperEQ(#a, #b, a, b))
#define EXPECT_NE(a, b) GTEST_SHIM_NONFATAL_(::testing::internal::CmpHelperNE(#a, #b, a, b))
#define EXPECT_LT(a, b) GTEST_SHIM_NONFATAL_(::testing::internal::CmpHelperLT(#a, #b, a, b))
#define EXPECT_LE(a, b) GTEST_SHIM_NONFATAL_(::testing::internal::CmpHelperLE(#a, #b, a, b))
#define EXPECT_GT(a, b) GTEST_SHIM_NONFATAL_(::testing::internal::CmpHelperGT(#a, #b, a, b))
#define EXPECT_GE(a, b) GTEST_SHIM_NONFATAL_(::testing::internal::CmpHelperGE(#a, #b, a, b))
#define EXPECT_TRUE(c) GTEST_SHIM_NONFATAL_(::testing::internal::BoolCheck(static_cast<bool>(c), #c, true))
#define EXPECT_FALSE(c) GTEST_SHIM_NONFATAL_(::testing::internal::BoolCheck(static_cast<bool>(c), #c, false))
#define EXPECT_FLOAT_EQ(a, b) GTEST_SHIM_NONFATAL_(::testing::internal::CmpHelperFloatEQ(#a, #b, a, b))
#define EXPECT_DOUBLE_EQ(a, b) GTEST_SHIM_NONFATAL_(::testing::internal::CmpHelperDoubleEQ(#a, #b, a, b))
#define EXPECT_NEAR(a, b, e) GTEST_SHIM_NONFATAL_(::testing::internal::CmpHelperNear(#a, #b, #e, a, b, e))
#define EXPECT_THROW(statement, exception) \
    GTEST_SHIM_NONFATAL_(::testing::internal::ThrowCheck<exception>([&]() { statement; }, #statement, #exception))
#define EXPECT_NO_THROW(statement) \
    GTEST_SHIM_NONFATAL_(::testing::internal::NoThrowCheck([&]() { statement; }, #statement))
#define EXPECT_ANY_THROW(statement) \
    GTEST_SHIM_NONFATAL_(::testing::internal::AnyThrowCheck([&]() { statement; }, #statement))

#define ASSERT_EQ(a, b) GTEST_SHIM_FATAL_(::testing::internal::CmpHelperEQ(#a, #b, a, b))
#define ASSERT_NE(a, b) GTEST_SHIM_FATAL_(::testing::internal::CmpHelperNE(#a, #b, a, b))
#define ASSERT_LT(a, b) GTEST_SHIM_FATAL_(::testing::internal::CmpHelperLT(#a, #b, a, b))
#define ASSERT_LE(a, b) GTEST_SHIM_FATAL_(::testing::internal::CmpHelperLE(#a, #b, a, b))
#define ASSERT_GT(a, b) GTEST_SHIM_FATAL_(::testing::internal::CmpHelperGT(#a, #b, a, b))
#define ASSERT_GE(a, b) GTEST_SHIM_FATAL_(::testing::internal::CmpHelperGE(#a, #b, a, b))
#define ASSERT_TRUE(c) GTEST_SHIM_FATAL_(::testing::internal::BoolCheck(static_cast<bool>(c), #c, true))
#define ASSERT_FALSE(c) GTEST_SHIM_FATAL_(::testing::internal::BoolCheck(static_cast<bool>(c), #c, false))
#define ASSERT_FLOAT_EQ(a, b) GTEST_SHIM_FATAL_(::testing::internal::CmpHelperFloatEQ(#a, #b, a, b))
#define ASSERT_DOUBLE_EQ(a, b) GTEST_SHIM_FATAL_(::testing::internal::CmpHelperDoubleEQ(#a, #b, a, b))
#define ASSERT_NEAR(a, b, e) GTEST_SHIM_FATAL_(::testing::internal::CmpHelperNear(#a, #b, #e, a, b, e))
#define ASSERT_THROW(statement, exception) \
    GTEST_SHIM_FATAL_(::testing::internal::ThrowCheck<exception>([&]() { statement; }, #statement, #exception))
#define ASSERT_NO_THROW(statement) \
    GTEST_SHIM_FATAL_(::testing::internal::NoThrowCheck([&]() { statement; }, #statement))
#define ASSERT_ANY_THROW(statement) \
    GTEST_SHIM_FATAL_(::testing::internal::AnyThrowCheck([&]() { statement; }, #statement))

#define ADD_FAILURE() ::testing::internal::AssertHelper{ __FILE__, __LINE__, "Failed" } = ::testing::Message()
#define FAIL() return ADD_FAILURE()
#define SUCCEED() static_cast<void>(0)

#endif // GTEST_XCTEST_SHIM_GTEST_H
