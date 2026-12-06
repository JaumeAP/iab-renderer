// GTestXCTestBridge.mm
//
// Runs the tests registered through gtest/gtest.h (the GoogleTest-compatible header of this folder)
// as XCTest tests: one test method of GoogleTestOnXCTest per registered test, named
// test_<suite>_<name>. Assertion failures and uncaught C++ exceptions become XCTest issues.

#import <XCTest/XCTest.h>
#import <objc/runtime.h>

#include <exception>
#include <set>
#include <string>

#include "gtest/gtest.h"

static XCTestCase *gCurrentTestCase = nil;

static NSString *StringFromUTF8OrLatin1(const std::string &text)
{
    NSString *string = [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding];
    if (string == nil)
    {
        string = [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSISOLatin1StringEncoding];
    }
    return string != nil ? string : @"<unreadable message>";
}

namespace testing
{
namespace internal
{
    void ReportFailure(const char *file, int line, const std::string &message)
    {
        XCTestCase *testCase = gCurrentTestCase;
        if (testCase == nil)
        {
            fprintf(stderr, "%s:%d: failure outside a running test: %s\n", file, line, message.c_str());
            return;
        }

        XCTSourceCodeLocation *location = [[XCTSourceCodeLocation alloc] initWithFilePath:StringFromUTF8OrLatin1(file)
                                                                               lineNumber:line];
        XCTSourceCodeContext *context = [[XCTSourceCodeContext alloc] initWithLocation:location];
        XCTIssue *issue = [[XCTIssue alloc] initWithType:XCTIssueTypeAssertionFailure
                                      compactDescription:StringFromUTF8OrLatin1(message)
                                     detailedDescription:nil
                                       sourceCodeContext:context
                                         associatedError:nil
                                             attachments:@[]];
        [testCase recordIssue:issue];
    }
} // namespace internal
} // namespace testing

static void RunRegisteredTest(XCTestCase *testCase, size_t index)
{
    gCurrentTestCase = testCase;
    try
    {
        testing::internal::Registry()[index].run();
    }
    catch (const std::exception &exception)
    {
        testing::internal::ReportFailure(__FILE__, __LINE__,
                                         std::string("Uncaught C++ exception: ") + exception.what());
    }
    catch (...)
    {
        testing::internal::ReportFailure(__FILE__, __LINE__, "Uncaught C++ exception of unknown type");
    }
    gCurrentTestCase = nil;
}

// A selector name made of letters, digits and underscores.
static std::string SelectorName(const testing::internal::TestRecord &record)
{
    std::string name = "test_" + record.suite + "_" + record.name;
    for (char &c : name)
    {
        if (!isalnum(static_cast<unsigned char>(c)))
        {
            c = '_';
        }
    }
    return name;
}

// Source files selected through the GTEST_XCTEST_FILES environment variable (paths separated by ':',
// as the compiler saw them in __FILE__). Unset or empty: every registered test is selected.
static std::set<std::string> SelectedFiles()
{
    std::set<std::string> files;
    const char *list = getenv("GTEST_XCTEST_FILES");
    if (list == nullptr)
    {
        return files;
    }
    std::string all(list);
    size_t start = 0;
    while (start <= all.size())
    {
        size_t end = all.find(':', start);
        if (end == std::string::npos)
        {
            end = all.size();
        }
        if (end > start)
        {
            files.insert(all.substr(start, end - start));
        }
        start = end + 1;
    }
    return files;
}

@interface GoogleTestOnXCTest : XCTestCase
@end

@implementation GoogleTestOnXCTest

+ (NSArray<NSInvocation *> *)testInvocations
{
    NSMutableArray<NSInvocation *> *invocations = [NSMutableArray array];
    const std::vector<testing::internal::TestRecord> &registry = testing::internal::Registry();
    std::set<std::string> usedNames;
    const std::set<std::string> selectedFiles = SelectedFiles();

    for (size_t i = 0; i < registry.size(); i++)
    {
        if (!selectedFiles.empty() && selectedFiles.count(registry[i].file) == 0)
        {
            continue;
        }

        // Tests that were separate executables upstream may share a suite and test name.
        std::string name = SelectorName(registry[i]);
        if (!usedNames.insert(name).second)
        {
            name += "_" + std::to_string(i);
            usedNames.insert(name);
        }

        SEL selector = sel_registerName(name.c_str());
        if (![self instancesRespondToSelector:selector])
        {
            IMP implementation = imp_implementationWithBlock(^(XCTestCase *testCase) {
                RunRegisteredTest(testCase, i);
            });
            class_addMethod(self, selector, implementation, "v@:");
        }

        NSInvocation *invocation =
            [NSInvocation invocationWithMethodSignature:[self instanceMethodSignatureForSelector:selector]];
        invocation.selector = selector;
        [invocations addObject:invocation];
    }
    return invocations;
}

@end
