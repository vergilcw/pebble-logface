#pragma once
// Minimal assertion helpers for host-side unit tests.
#include <stdio.h>

static int s_failures = 0;

#define EXPECT_EQ(actual, expected)                                                        \
  do {                                                                                     \
    long a_ = (long)(actual), e_ = (long)(expected);                                       \
    if (a_ != e_) {                                                                        \
      printf("FAIL %s:%d: %s = %ld, expected %ld\n", __FILE__, __LINE__, #actual, a_, e_); \
      s_failures++;                                                                        \
    }                                                                                      \
  } while (0)

#define EXPECT_NEAR(actual, expected, tolerance)                                                  \
  do {                                                                                            \
    long a_ = (long)(actual), e_ = (long)(expected), t_ = (long)(tolerance);                      \
    if (a_ < e_ - t_ || a_ > e_ + t_) {                                                           \
      printf("FAIL %s:%d: %s = %ld, expected %ld +/- %ld\n", __FILE__, __LINE__, #actual, a_, e_, t_); \
      s_failures++;                                                                               \
    }                                                                                             \
  } while (0)

static inline int test_report(const char *suite) {
  if (s_failures) {
    printf("%s: %d failure(s)\n", suite, s_failures);
    return 1;
  }
  printf("%s: all tests passed\n", suite);
  return 0;
}
