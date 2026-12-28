/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SOURCE_TREE_H
#define SOURCE_TREE_H

/**
 * Names a file or folder of the source tree the test program was built from.
 * @behavior Joins the source root and the relative path. Stops the test with a message when the path does not fit or the
 *           table of paths is full.
 * @invariant The same relative path gives the same pointer, valid for the life of the program. Not safe across threads.
 */
const char *Test_SourcePath(const char *relative);

#endif
