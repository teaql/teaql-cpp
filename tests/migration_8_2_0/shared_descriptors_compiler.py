"""Compile actual public map boundaries and reject missing ownership/layout."""
import argparse
import gzip
import json
import os
from pathlib import Path
import subprocess
import tempfile
import shared_descriptors_inputs as c

PREFIX = '#include <teaql/core.hpp>\nusing namespace teaql;\n'
POSITIVES = [
"""void test(Memory memory) {
 EntityDescriptor value(std::allocator_arg, Allocator(memory), \"School\");
 value.table(\"school\").property(\"name\", DataType::Text).not_null();
 EntityDescriptor copy(std::allocator_arg, Allocator(memory), value);
 const auto& data = copy.read();
 static_assert(std::same_as<decltype(data.joined_parent.get()), const EntityDescriptor*>);
 (void)std::ranges::count_if(data.properties, [](const auto& property) { return property.nullable; });
}""",
"""void test(EntityDescriptor& value, const EntityDescriptor& immutable) {
 String& writable_name = value.name;
 const String& readonly_name = immutable.name;
 value.symbols = nullptr;
 value.data_service.emplace(\"service\", value.memory_resource());
 value.audit_mask_fields.clear(); value.audit_max_length(0);
}"""]
NEGATIVES = [
 'void test() { EntityDescriptor value; }',
 'void test(const EntityDescriptor& value) { auto copy = value; }',
 'void test(const EntityDescriptor& value) { value.read().properties.front().column(\"changed\"); }',
 'void test(const EntityDescriptor& value) { value.read().joined_parent->table(\"changed\"); }',
 'void test(const EntityDescriptor& value) { value.name = \"changed\"; }',
 'void test(EntityDescriptor& value) { auto escaped = value.name; }',
 'void test(const EntityDescriptor& value) { auto escaped = value.read(); }']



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
    report = {'schema': 'teaql.cpp.shared_descriptors_compiler.v1', 'compiler': compiler,
              'compiler_sha256': c.digest(compiler), 'cases': [], 'whole_stage_complete': False}
    with tempfile.TemporaryDirectory(prefix='teaql_shared_descriptors_compiler_') as temporary:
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
                          'Public descriptor ownership/const propagation compile contract differs')
    report.update(status='passed', positive_cases=len(POSITIVES), negative_cases=len(NEGATIVES),
                  owned_directory_removed=not owned.exists())
    if args.record:
        args.record.parent.mkdir(parents=True, exist_ok=True)
        args.record.write_bytes(gzip.compress((json.dumps(report, indent=2) + '\n').encode(), mtime=0))
    print(json.dumps({key: report[key] for key in ['status', 'positive_cases', 'negative_cases', 'owned_directory_removed']}))


if __name__ == '__main__':
    main()
