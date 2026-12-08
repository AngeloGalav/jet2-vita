r"""The 32-bit pointers of static data, for clang.

A pointer member of the game's structures is 32 bits wide (tools/x64rewrite.py), and the game's tables are full of
them: a setting's name, a file's loader, another table. In a table's initializer clang writes such a pointer as the
address converted to the 32-bit address space,

    ptr addrspace(270) addrspacecast (ptr @name to ptr addrspace(270))

which LLVM's code generator cannot put in static data ("unsupported expression in static initializer"). The same
value written as the address taken as a 32-bit integer,

    ptr addrspace(270) inttoptr (i32 ptrtoint (ptr @name to i32) to ptr addrspace(270))

it emits as what MSVC emits: four bytes with a 32-bit relocation of the name. static_pointers makes the second of
the first in the initializers of an LLVM assembly text. build.py compiles a unit to assembly, passes it through
here, and compiles the result to the object.

It also mends one comparison clang writes wrongly. For `(p = (T *)q->member) != NULL`, with member a 32-bit
pointer, clang compares the 32-bit value with a native null,

    icmp ne ptr addrspace(270) %5, ptr null

which is not valid LLVM assembly: the null is given the first operand's type."""
import re

CAST = 'addrspacecast (ptr '
NULL_COMPARE = re.compile(r'(icmp \w+ ptr addrspace\(\d+\) [^,\n]+, )ptr null')


def operand_end(line, i):
    """The index after the constant that starts at i: a name, or an expression with its parentheses."""
    depth = 0
    while i < len(line):
        c = line[i]
        if c == '"':
            i = line.index('"', i + 1)
        elif c == '(':
            depth += 1
        elif c == ')':
            if depth == 0:
                return i
            depth -= 1
        elif c == ' ' and depth == 0 and line.startswith(' to ptr addrspace(', i):
            return i
        i += 1
    return i


def static_pointers(ir):
    out = []
    for line in ir.split('\n'):
        if line.startswith('@') and CAST in line:
            parts, pos = [], 0
            while True:
                at = line.find(CAST, pos)
                if at < 0:
                    break
                start = at + len(CAST)
                end = operand_end(line, start)
                tail = ' to ptr addrspace('
                if not line.startswith(tail, end):
                    parts.append(line[pos:start])
                    pos = start
                    continue
                close = line.index('))', end) + 2
                space = line[end + len(tail):close - 2]
                parts.append(line[pos:at])
                parts.append(f'inttoptr (i32 ptrtoint (ptr {line[start:end]} to i32) to ptr addrspace({space}))')
                pos = close
            parts.append(line[pos:])
            line = ''.join(parts)
        out.append(line)
    return NULL_COMPARE.sub(r'\1null', '\n'.join(out))


if __name__ == '__main__':
    import sys
    sys.stdout.write(static_pointers(open(sys.argv[1], encoding='utf-8').read()))
