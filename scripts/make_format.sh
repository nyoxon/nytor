#! /usr/bin/env sh

FILE=".clang-format"

touch $FILE

cat > $FILE <<EOF
BasedOnStyle: LLVM

Language: Cpp

# Indentation
IndentWidth: 4
TabWidth: 4
UseTab: Always

# Line width
ColumnLimit: 70
ContinuationIndentWidth: 4

# Braces
BreakBeforeBraces: Custom

BraceWrapping:
  AfterFunction: true
  AfterControlStatement: MultiLine
  BeforeElse: true

# Short constructs
AllowShortBlocksOnASingleLine: Never
AllowShortFunctionsOnASingleLine: None
AllowShortIfStatementsOnASingleLine: Never
AllowShortLoopsOnASingleLine: false
AllowShortLambdasOnASingleLine: None

# Braces are mandatory
InsertBraces: true

# Function arguments and parameters
BinPackArguments: false
BinPackParameters: false
AlignAfterOpenBracket: AlwaysBreak

# Expressions
AlignOperands: DontAlign
BreakBeforeBinaryOperators: None

# Declarations and assignments
AlignConsecutiveAssignments: None
AlignConsecutiveDeclarations: None

# Empty lines
MaxEmptyLinesToKeep: 2
KeepEmptyLinesAtTheStartOfBlocks: false

# Pointers
DerivePointerAlignment: false
PointerAlignment: Left


# Comments
ReflowComments: false

# Includes
SortIncludes: false
EOF