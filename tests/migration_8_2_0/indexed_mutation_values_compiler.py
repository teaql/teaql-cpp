"""Compile actual public map boundaries and reject missing ownership/layout."""
import argparse
import gzip
import json
import os
from pathlib import Path
import subprocess
import tempfile
import indexed_mutation_values_inputs as c

PREFIX = '''#include <teaql/core.hpp>
using namespace teaql;
constexpr auto& model = ModelSymbols::literal<struct Generation, "Item">();
constexpr auto& symbols = EntitySymbols::literal<struct Definition, model, EntityTypeId{0}, SymbolNames<"id", "name">>();
'''
POSITIVES = [
'''void read(const Record&);
void test(Memory memory, Record& row, MutationValues& values, const MutationValues& immutable) {
 row = std::move(values.fields);
 Value nested(memory, std::move(values.fields));
 read(immutable.fields); read(std::move(values.fields)); row.swap(values.fields);
}''',
'''void test(Arena& arena) {
 arena.make<MutationField>(symbols, FieldSlot{1}); arena.make<MutationField>("name");
 arena.make<MutationValues>();
}''',
'''static_assert(std::ranges::input_range<NamedEntries>);
static_assert(std::ranges::input_range<FieldEntries>);
void test(Memory memory, MutationValues& values) {
 auto copied = values.clone_with_capacity(memory, SIZE_MAX);
 auto fields = std::move(copied).into_fields(memory);
}''']
NEGATIVES = [
 'void test() { MutationValues values; }',
 'void test(const MutationValues& values) { auto copied = values; }',
 'void test(MutationValues& values) { values.get_slot(FieldSlot{1}); }',
 'void test(MutationValues& values) { values.get_slot(symbols, RelationSlot{1}); }',
 'void test(MutationValues& values) { values.into_fields(); }',
 'void test() { MutationField field("name"); }']


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--record', type=Path)
    args = parser.parse_args()
    compiler = os.environ.get('CXX')
    c.require(compiler and Path(compiler).is_file() and
              Path(compiler).resolve().is_relative_to((c.ROOT / '.tools/toolchains/llvm-23.1.3').resolve()),
              'Configure the locked compiler by activating scripts/toolchains/activate.sh')
    flags = ['--gcc-install-dir=' + str(c.ROOT / '.tools/toolchains/gcc-16.2.0/lib/gcc/x86_64-conda-linux-gnu/16.2.0'),
             '-std=c++20', '-fsyntax-only']
    for package in ['teaql_core', 'teaql_memory', 'teaql_async']:
        flags += ['-I', str(c.ROOT / package / 'include')]
    report = {'schema': 'teaql.cpp.indexed_mutation_values_compiler.v1', 'compiler': compiler,
              'compiler_sha256': c.digest(compiler), 'cases': [], 'whole_stage_complete': False}
    with tempfile.TemporaryDirectory(prefix='teaql_indexed_mutation_values_compiler_') as temporary:
        owned = Path(temporary)
        report['owned_directory'] = str(owned)
        for positive, bodies in [(True, POSITIVES), (False, NEGATIVES)]:
            for index, body in enumerate(bodies):
                source = owned / ('positive' if positive else 'negative')
                source = source.with_name(source.name + '_' + str(index) + '.cpp')
                source.write_text(PREFIX + body + '\n')
                command = [compiler, *flags, str(source)]
                result = subprocess.run(command, cwd=owned, text=True, capture_output=True)
                report['cases'].append({'positive': positive, 'source': source.read_text(), 'command': command,
                    'exit_code': result.returncode, 'stdout': result.stdout, 'stderr': result.stderr})
                c.require(result.returncode == 0 if positive else result.returncode == 1 and 'error:' in result.stderr,
                          'Public mutation ownership or map conversion compile contract differs')
    report.update(status='passed', positive_cases=len(POSITIVES), negative_cases=len(NEGATIVES),
                  owned_directory_removed=not owned.exists())
    if args.record:
        args.record.parent.mkdir(parents=True, exist_ok=True)
        args.record.write_bytes(gzip.compress((json.dumps(report, indent=2) + '\n').encode(), mtime=0))
    print(json.dumps({key: report[key] for key in ['status', 'positive_cases', 'negative_cases', 'owned_directory_removed']}))


if __name__ == '__main__':
    main()
