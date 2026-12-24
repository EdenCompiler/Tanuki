#ifndef LEAF_NATIVE_KERNEL_H
#define LEAF_NATIVE_KERNEL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
/* Trusted build-time, bounded f32 compiler; no execution of external code.
   Syntax: (kernel name (arrays...) (scalars...) stride (output lane expr)...)
   Use (inplace name ...) for read-only access to the destination record
   until every output lane is computed. Build with -ffp-contract=off. */
typedef struct {
    unsigned kernels,nodes,folded,reused,outputs;
    char error[192];
} LeafKernelReport;
bool leaf_kernel_compile_llvm(const char *source,FILE *out,LeafKernelReport *report);
bool leaf_kernel_compile_c(const char *source,FILE *out,LeafKernelReport *report);
#endif
