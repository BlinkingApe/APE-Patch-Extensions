#pragma once
#include <math.h>
#include <stdio.h>
static int checks, failures;
#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #x); } } while (0)
#define NEAR(got, want, tol) do { double g_ = (got), w_ = (want); checks++; \
    if (!(fabs(g_ - w_) <= (tol))) { failures++; printf("%s:%d: %s is %g, expected %g\n", __FILE__, __LINE__, #got, g_, w_); } } while (0)
#define DONE(name) (printf("%s: %d checks, %d failed\n", name, checks, failures), failures != 0)
