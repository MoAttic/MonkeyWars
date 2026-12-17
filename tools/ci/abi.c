// SPDX-License-Identifier: GPL-3.0-or-later
#include <clang-c/Index.h>
#include <stdio.h>
#include <string.h>

// Compare ABI categories, not spelling. Arrays and functions decay only in parameters.
static char kind(CXType t, int parameter) {
    enum CXTypeKind k = clang_getCanonicalType(t).kind;
    if (k == CXType_Pointer ||
        (parameter &&
         (k == CXType_ConstantArray || k == CXType_IncompleteArray || k == CXType_VariableArray ||
          k == CXType_FunctionProto || k == CXType_FunctionNoProto)))
        return 'P';
    if ((k >= CXType_Bool && k <= CXType_Int128) || k == CXType_Enum)
        return 'I';
    return '-';
}
// A direct function cast can bypass a correct declaration at the call site.
static enum CXChildVisitResult cast_target(CXCursor c, CXCursor parent, CXClientData data) {
    (void)parent;
    enum CXCursorKind k = clang_getCursorKind(c);
    if (k == CXCursor_UnexposedExpr || k == CXCursor_ParenExpr || k == CXCursor_UnaryOperator)
        return CXChildVisit_Recurse;
    if (k == CXCursor_DeclRefExpr &&
        clang_getCursorKind(clang_getCursorReferenced(c)) == CXCursor_FunctionDecl) {
        *(CXCursor *)data = clang_getCursorReferenced(c);
        return CXChildVisit_Break;
    }
    return CXChildVisit_Continue;
}
static enum CXChildVisitResult visit(CXCursor c, CXCursor parent, CXClientData data) {
    (void)parent;
    (void)data;
    enum CXCursorKind cursor = clang_getCursorKind(c);
    if (cursor == CXCursor_CStyleCastExpr) {
        CXType t = clang_getCanonicalType(clang_getCursorType(c));
        if (t.kind != CXType_Pointer)
            return CXChildVisit_Recurse;
        t = clang_getPointeeType(t);
        if (t.kind != CXType_FunctionProto && t.kind != CXType_FunctionNoProto)
            return CXChildVisit_Recurse;
        CXCursor target = clang_getNullCursor();
        clang_visitChildren(c, cast_target, &target);
        if (clang_getCursorLinkage(target) == CXLinkage_External) {
            CXFile file;
            unsigned line;
            clang_getExpansionLocation(clang_getCursorLocation(c), &file, &line, NULL, NULL);
            CXString path = clang_getFileName(file), name = clang_getCursorSpelling(target);
            printf("%s C %s:%u %c", clang_getCString(name), clang_getCString(path), line,
                   kind(clang_getResultType(t), 0));
            for (int i = 0; i < clang_getNumArgTypes(t); i++)
                putchar(kind(clang_getArgType(t, i), 1));
            putchar('\n');
            clang_disposeString(path);
            clang_disposeString(name);
        }
        return CXChildVisit_Recurse;
    }
    if ((cursor != CXCursor_FunctionDecl && cursor != CXCursor_VarDecl) ||
        clang_getCursorLinkage(c) != CXLinkage_External)
        return CXChildVisit_Recurse;
    CXFile file;
    unsigned line;
    clang_getExpansionLocation(clang_getCursorLocation(c), &file, &line, NULL, NULL);
    if (!file || clang_Location_isInSystemHeader(clang_getCursorLocation(c)))
        return CXChildVisit_Continue;
    CXString path = clang_getFileName(file), name = clang_getCursorSpelling(c);
    CXType result =
        cursor == CXCursor_FunctionDecl ? clang_getCursorResultType(c) : clang_getCursorType(c);
    printf("%s %c %s:%u %c", clang_getCString(name), clang_isCursorDefinition(c) ? 'D' : 'E',
           clang_getCString(path), line, kind(result, 0));
    for (int i = 0; i < clang_Cursor_getNumArguments(c); i++)
        putchar(kind(clang_getCursorType(clang_Cursor_getArgument(c, i)), 1));
    putchar('\n');
    clang_disposeString(path);
    clang_disposeString(name);
    return CXChildVisit_Recurse;
}
int main(int argc, char **argv) {
    CXIndex idx = clang_createIndex(0, 0);
    int failed = 0, i = 1;
    for (; i < argc && strcmp(argv[i], "--"); i++) {
    }
    int count = i - 1;
    if (++i >= argc)
        return 1;
    for (; i < argc; i++) {
        CXTranslationUnit tu = clang_parseTranslationUnit(
            idx, argv[i], (const char *const *)(argv + 1), count, NULL, 0, 0);
        if (!tu) {
            fprintf(stderr, "%s: parse failed\n", argv[i]);
            return 1;
        }
        for (unsigned j = 0; j < clang_getNumDiagnostics(tu); j++) {
            CXDiagnostic d = clang_getDiagnostic(tu, j);
            if (clang_getDiagnosticSeverity(d) >= CXDiagnostic_Error) {
                CXString msg = clang_formatDiagnostic(d, clang_defaultDiagnosticDisplayOptions());
                fprintf(stderr, "%s\n", clang_getCString(msg));
                clang_disposeString(msg);
                failed = 1;
            }
            clang_disposeDiagnostic(d);
        }
        clang_visitChildren(clang_getTranslationUnitCursor(tu), visit, NULL);
        clang_disposeTranslationUnit(tu);
    }
    clang_disposeIndex(idx);
    return failed;
}
