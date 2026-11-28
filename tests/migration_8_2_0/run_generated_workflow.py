"""Compile and execute a maintained business probe against sealed generated sources."""
import argparse
import json
import os
from pathlib import Path
import shlex
import tempfile

from run_generator_compiler import ROOT, load_worker
from replay_cpp_generation import reference_inputs
from query_metadata_observer_sources import current_sources
from generated_library_contract import library_directory
from generated_query_oracle import observations
from generated_matching_oracle import observations as matching_observations, generated_observations
from generated_request_state_oracle import (observations as request_state_observations,
    cpp_observations as cpp_request_state_observations, NATIVE_METHODS)
from query_publication_oracle import observations as publication_observations
from query_publication_execution_oracle import observations as publication_execution_observations
from query_live_resolution_oracle import observations as live_resolution_observations
import generated_rollup_oracle
import expression_runtime_oracle
import generated_expression_profiles_oracle
import generated_expression_sqlite_oracle
import generated_model_json_oracle
import generated_model_json_sqlite_oracle
import generated_json_extended_oracle
import generated_checker_oracle
import generated_checker_override_oracle
import generated_graph_save_oracle
import generated_outer_transaction_oracle
import generated_business_id_oracle
import generated_inherited_graph_oracle
import generated_inherited_graph_prepared_oracle
import generated_inherited_checker_oracle
import generated_inherited_projection_oracle
import generated_scalar_candidates_oracle
import generated_sample_fields_oracle
import generated_sample_types_oracle
import generated_sample_progress_oracle
import generated_sample_progress_family_ids_oracle
import constant_topology_oracle
import constant_metadata_oracle
import constant_id_oracle
import constant_variants_governance_oracle
import constant_temporal_oracle
import sample_workflows_oracle
import sample_operands_runtime_oracle
import custom_sample_oracle
import sample_info_oracle
import business_id_variants_oracle
import business_id_lookups_oracle
import business_id_sample_oracle
import request_execution_oracle
import request_execution_quoted_fk_oracle
import page_convenience_oracle
import query_metadata_observer_oracle
import generated_top_n_oracle
import generated_top_n_default_oracle
import generated_nullable_candidates_oracle
import generated_candidates_oracle
import generated_catalog_sample_oracle
import generated_inherited_scoped_projection_oracle
import generated_checker_presentation_oracle
from generated_views_oracle import observations as generated_views_observations
from generated_views_sqlite_oracle import observations as generated_views_sqlite_observations
from list_preparation_oracle import observations as list_preparation_observations


def generation_reference(generation, cpp):
    job = load_worker()
    direct = cpp.get('schema') == 'teaql.cpp.m6_current_compiler_probe.v1'
    if direct:
        original_bytes = Path(generation).read_bytes()
        job.require(job.strict_json(original_bytes) == cpp, 'Use the complete actual generation receipt')
        original_sha256 = job.sha(original_bytes)
        parent = cpp
    else:
        original_bytes = Path(cpp['reference_receipt']).read_bytes()
        original_sha256 = cpp['reference_sha256']
        parent = job.strict_json(original_bytes)
    _, reference, _ = reference_inputs(original_bytes, Path(parent['worker_receipt']).read_bytes(),
        original_sha256, Path(parent['model']).read_bytes())
    if direct:
        job.require(cpp['generated_sources'] == reference['cpp_sources']
                    and cpp['worker_sha256'] == reference['worker_sha256'],
                    'Bind direct C++ generation to its unchanged complete worker emission')
    return reference


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--generation', type=Path, required=True)
    parser.add_argument('--generated', type=Path, required=True)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--support-source', type=Path, action='append', default=[])
    result = parser.add_mutually_exclusive_group(required=True)
    result.add_argument('--expected')
    result.add_argument('--oracle', type=Path)
    parser.add_argument('--oracle-source', type=Path)
    parser.add_argument('--oracle-family', choices=['statistical', 'matching', 'matching_generated', 'request_state', 'publication', 'publication_execution', 'live_resolution', 'generated_rollup', 'generated_rollup_execution', 'generated_views', 'generated_views_sqlite', 'list_preparation', 'expression_runtime', 'expression_profiles', 'expression_sqlite', 'generated_model_json', 'generated_model_json_sqlite', 'generated_json_configuration', 'generated_json_batch', 'generated_checker', 'generated_checker_override', 'generated_graph_save', 'generated_checker_presentation', 'generated_outer_transaction', 'generated_business_id', 'generated_inherited_graph', 'generated_inherited_graph_prepared', 'generated_inherited_checker', 'generated_inherited_projection', 'generated_inherited_scoped_projection', 'generated_catalog_sample', 'generated_candidates', 'generated_nullable_candidates', 'generated_scalar_candidates', 'generated_sample_fields', 'generated_sample_types', 'constant_topology', 'generated_sample_progress', 'generated_sample_progress_family_ids', 'constant_metadata', 'constant_id', 'constant_variants_governance', 'constant_variants_governance_legacy_view', 'constant_temporal', 'sample_workflows_execution', 'sample_workflows_automatic_schema', 'sample_workflows_state', 'sample_operands_runtime', 'custom_sample', 'sample_info', 'business_id_variants', 'business_id_lookups', 'business_id_sample', 'request_execution', 'request_execution_quoted_fk', 'page_convenience', 'query_metadata_observer', 'generated_top_n', 'generated_top_n_default'], default='statistical')
    parser.add_argument('--timeout-seconds', type=int, default=600)
    parser.add_argument('--profile', choices=['native', 'sanitize'], default='native')
    parser.add_argument('--receipt', type=Path, required=True)
    parser.add_argument('--current-layout', action='store_true')
    args = parser.parse_args()
    job = load_worker()
    job.require(1 <= args.timeout_seconds <= 1800, 'Keep an explicit bounded workflow timeout')
    generation, generated, source, receipt = [path.resolve() for path in
        [args.generation, args.generated, args.source, args.receipt]]
    support_sources = [path.resolve() for path in args.support_source]
    job.require(all(path.is_file() and path.is_relative_to(ROOT) for path in support_sources),
                'Require actual project-owned supporting observer sources')
    support_hashes = {str(path.relative_to(ROOT)): job.sha(path.read_bytes()) for path in support_sources}
    job.require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve workflow reports')
    cpp = job.strict_json(generation.read_bytes())
    job.require(cpp['complete'] is True and cpp['owned_directory_removed'] is True
        and cpp['generated_sources'] == job.file_manifest(generated),
        'Require the actual generated source and its complete emission receipt')
    library = library_directory(generated, cpp['generated_sources'], current=args.current_layout)
    reference_worker = generation_reference(generation, cpp)
    oracle = None
    if args.oracle is not None:
        oracle = job.strict_json(args.oracle.read_bytes())
        job.require(args.oracle_source is not None, 'The original probe source is required')
        validate = {'statistical': observations, 'matching': matching_observations,
                    'matching_generated': generated_observations,
                    'request_state': cpp_request_state_observations,
                    'publication': publication_observations,
                    'publication_execution': publication_execution_observations,
                    'generated_rollup': generated_rollup_oracle.publication,
                    'generated_rollup_execution': generated_rollup_oracle.execution,
                    'expression_runtime': expression_runtime_oracle.observations,
                    'expression_profiles': generated_expression_profiles_oracle.observations,
                    'expression_sqlite': generated_expression_sqlite_oracle.observations,
                    'generated_model_json': generated_model_json_oracle.observations,
                    'generated_model_json_sqlite': generated_model_json_sqlite_oracle.observations,
                    'generated_json_configuration': generated_json_extended_oracle.configuration_observations,
                    'generated_json_batch': generated_json_extended_oracle.batch_observations,
                    'generated_checker': generated_checker_oracle.observations,
                    'generated_checker_override': generated_checker_override_oracle.observations,
                    'generated_graph_save': generated_graph_save_oracle.observations,
                    'generated_outer_transaction': generated_outer_transaction_oracle.observations,
                    'generated_business_id': generated_business_id_oracle.observations,
                    'generated_inherited_graph': generated_inherited_graph_oracle.observations,
                    'generated_inherited_graph_prepared': generated_inherited_graph_prepared_oracle.observations,
                    'generated_inherited_checker': generated_inherited_checker_oracle.observations,
                    'generated_inherited_projection': generated_inherited_projection_oracle.observations,
                    'generated_inherited_scoped_projection': generated_inherited_scoped_projection_oracle.observations,
                    'generated_catalog_sample': generated_catalog_sample_oracle.observations,
                    'generated_candidates': generated_candidates_oracle.observations,
                    'generated_nullable_candidates': generated_nullable_candidates_oracle.observations,
                    'generated_scalar_candidates': generated_scalar_candidates_oracle.observations,
                    'generated_sample_fields': generated_sample_fields_oracle.observations,
                    'generated_sample_types': generated_sample_types_oracle.observations,
                    'generated_sample_progress': generated_sample_progress_oracle.observations,
                    'generated_sample_progress_family_ids': generated_sample_progress_family_ids_oracle.observations,
                    'constant_topology': constant_topology_oracle.observations,
                    'constant_metadata': constant_metadata_oracle.observations,
                    'constant_id': constant_id_oracle.observations,
                    'constant_variants_governance': constant_variants_governance_oracle.observations,
                    'constant_variants_governance_legacy_view': constant_variants_governance_oracle.legacy_observations,
                    'constant_temporal': constant_temporal_oracle.observations,
                    'sample_workflows_execution': sample_workflows_oracle.execution_observations,
                    'sample_workflows_automatic_schema': sample_workflows_oracle.automatic_observations,
                    'sample_workflows_state': sample_workflows_oracle.state_observations,
                    'sample_operands_runtime': sample_operands_runtime_oracle.cpp_observations,
                    'custom_sample': custom_sample_oracle.cpp_observations,
                    'sample_info': sample_info_oracle.cpp_observations,
                    'business_id_variants': business_id_variants_oracle.cpp_observations,
                    'business_id_lookups': business_id_lookups_oracle.cpp_observations,
                    'business_id_sample': business_id_sample_oracle.cpp_observations,
                    'request_execution': request_execution_oracle.cpp_observations,
                    'request_execution_quoted_fk': request_execution_quoted_fk_oracle.cpp_observations,
                    'page_convenience': page_convenience_oracle.cpp_observations,
                    'query_metadata_observer': query_metadata_observer_oracle.cpp_observations,
                    'generated_top_n': generated_top_n_oracle.cpp_observations,
                    'generated_top_n_default': generated_top_n_default_oracle.cpp_observations,
                    'generated_checker_presentation': generated_checker_presentation_oracle.observations,
                    'generated_views': generated_views_observations,
                    'generated_views_sqlite': generated_views_sqlite_observations,
                    'list_preparation': list_preparation_observations,
                    'live_resolution': live_resolution_observations}[args.oracle_family]
        expected_observation = validate(oracle, reference_worker, args.oracle_source.read_bytes())
        if args.oracle_family == 'generated_checker_presentation':
            generated_checker_presentation_oracle.require_artifact(
                (generated / 'teaql/checker-model.json').read_bytes())
    build = ROOT / ('build_native_current' if args.profile == 'native' else 'build_sanitize_current')
    commands = job.strict_json((build / 'compile_commands.json').read_bytes())
    entry = next(row for row in commands if row['file'].endswith(
        '/tests/parity/derived_query_diagnostics_probe.cpp'))
    command = shlex.split(entry['command'])
    for flag in ['-o', '-MF', '-MT']:
        while flag in command:
            index = command.index(flag)
            del command[index:index + 2]
    command = [part for part in command if part not in ['-c', '-MD', entry['file']]]
    libraries = [build / package / ('lib' + package + '.a') for package in
        ['teaql_provider_sqlite', 'teaql_runtime', 'teaql_sql', 'teaql_data_service',
         'teaql_core', 'teaql_memory']]
    libraries.append(ROOT / '.tools/toolchains/sqlite-3.53.2/lib_native/libsqlite3.a')
    job.require(all(path.is_file() for path in libraries), 'Build current libraries first')
    production = current_sources()
    record = dict(schema='teaql.cpp.m6_generated_workflow.v1', complete=False,
        profile=args.profile, generation_receipt=str(generation),
        generation_sha256=job.sha(generation.read_bytes()),
        driver_source=Path(__file__).read_text(), source=str(source),
        source_sha256=job.sha(source.read_bytes()), production_sha256=production,
        libraries={str(path): job.sha(path.read_bytes()) for path in libraries},
        steps=[], whole_goal_complete=False)
    record['support_sources_sha256'] = support_hashes
    additional = [ROOT / package / 'include/teaql' / name for package, name in [
        ('teaql_core', 'core/request_matching.hpp'),
        ('teaql_runtime', 'runtime/generated_query_matching.hpp')]]
    record['additional_production_sha256'] = {str(path.relative_to(ROOT)): job.sha(path.read_bytes())
                                            for path in additional if path.is_file()}

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    if oracle is not None:
        if args.oracle_family == 'sample_operands_runtime':
            record['original_expected'] = sample_operands_runtime_oracle.observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_method_spellings'] = sample_operands_runtime_oracle.NATIVE_METHODS
        if args.oracle_family == 'custom_sample':
            record['original_expected'] = custom_sample_oracle.observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_sample_info_facade'] = dict(interface='SampleDataLogSink',
                original_info_target=custom_sample_oracle.INFO_TARGET,
                original_source_records_retained=True, native_source_provenance_invented=False)
        if args.oracle_family == 'generated_top_n_default':
            record['original_observation'] = dict(path=str(args.oracle.resolve()),
                sha256=job.sha(args.oracle.read_bytes()), raw_original_retained=True)
            record['native_relation_frames'] = generated_top_n_default_oracle.NATIVE_FRAMES
            record['clock_comparison'] = 'Validate raw instants; compare the retained and provider-default boundaries'
        if args.oracle_family == 'generated_top_n':
            record['original_observation'] = dict(path=str(args.oracle.resolve()),
                sha256=job.sha(args.oracle.read_bytes()), raw_original_retained=True)
            record['native_relation_frames'] = generated_top_n_oracle.NATIVE_FRAMES
            record['clock_comparison'] = 'Validate raw root instants; retain compact per-case comparison hashes'
        if args.oracle_family == 'query_metadata_observer':
            record['original_expected'] = query_metadata_observer_oracle.observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_count_frames'] = dict(metadata=12, operator_logs=18,
                original=query_metadata_observer_oracle.RUST_FRAME,
                native=query_metadata_observer_oracle.CPP_FRAME)
            record['clock_comparison'] = 'Validate raw root instants; project only structural clock fields'
        if args.oracle_family == 'page_convenience':
            record['original_expected'] = page_convenience_oracle.observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            _, cases = page_convenience_oracle.inputs()
            _, record['compatibility_exception'] = page_convenience_oracle.adapt(
                record['original_expected'], cases)
            record['native_count_frames'] = page_convenience_oracle.NATIVE_FRAMES
        if args.oracle_family in ['request_execution', 'request_execution_quoted_fk']:
            record['original_expected'] = request_execution_oracle.observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_count_frames'] = request_execution_oracle.NATIVE_FRAMES
            if args.oracle_family == 'request_execution_quoted_fk':
                _, cases = request_execution_oracle.inputs()
                _, record['compatibility_exception'] = request_execution_quoted_fk_oracle.adapt(
                    record['original_expected'], cases)
        if args.oracle_family == 'business_id_sample':
            record['original_expected'] = business_id_sample_oracle.observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_sample_info_target'] = business_id_sample_oracle.CPP_TARGET
        if args.oracle_family == 'business_id_lookups':
            record['original_expected'] = business_id_lookups_oracle.observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_count_frames'] = business_id_lookups_oracle.NATIVE_COUNT_FRAMES
        if args.oracle_family == 'business_id_variants':
            record['original_expected'] = business_id_variants_oracle.observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_method_spellings'] = business_id_variants_oracle.NATIVE_CALLS
            record['native_resource_type_spellings'] = business_id_variants_oracle.RESOURCE_MESSAGES
        if args.oracle_family == 'sample_info':
            record['original_expected'] = sample_info_oracle.observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_sample_info_target'] = sample_info_oracle.CPP_TARGET
        if args.oracle_family in ['sample_workflows_execution', 'sample_workflows_automatic_schema']:
            record['original_expected'] = sample_workflows_oracle.raw_observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['complete_source_partition'] = dict(execution=46, automatic_schema=1)
            record['selected_observation_scope'] = expected_observation['scope']
        if args.oracle_family == 'constant_variants_governance_legacy_view':
            record['observation_configuration'] = 'explicit public readonly compatibility view before complete Policy Debug'
            record['implicit_legacy_cache_allocation_parity'] = False
            record['new_compatibility_exception_accepted'] = False
        if args.oracle_family == 'generated_sample_progress_family_ids':
            record['original_expected'] = generated_sample_progress_family_ids_oracle.raw_observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['reference_configuration'] = 'public InternalIdGenerator family adapter'
            record['default_baseline_acceptance'] = False
            record['compatibility_decision_accepted'] = False
        if args.oracle_family == 'generated_sample_progress':
            record['original_expected'] = generated_sample_progress_oracle.raw_observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['sample_log_facade_adaptation'] = dict(original_level='INFO',
                original_target=generated_sample_progress_oracle.TARGET,
                cpp_capability='Context SampleDataLogSink.info', compared_payload='complete ordered messages')
        if args.oracle_family == 'constant_topology':
            record['original_expected'] = constant_topology_oracle.raw_observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_calls'] = constant_topology_oracle.NATIVE_CALLS
            record['native_method_spellings'] = constant_topology_oracle.NATIVE_METHODS
        if args.oracle_family == 'generated_nullable_candidates':
            record['original_expected'] = generated_nullable_candidates_oracle.raw_observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_calls'] = generated_nullable_candidates_oracle.NATIVE_CALLS
        if args.oracle_family == 'generated_candidates':
            record['original_expected'] = generated_candidates_oracle.raw_observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_calls'] = generated_candidates_oracle.NATIVE_CALLS
        if args.oracle_family == 'generated_model_json_sqlite':
            record['original_expected'] = generated_model_json_sqlite_oracle.raw_observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_calls'] = generated_model_json_sqlite_oracle.NATIVE_CALLS
        if args.oracle_family == 'expression_sqlite':
            record['original_expected'] = generated_expression_sqlite_oracle.raw_observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_calls'] = generated_expression_sqlite_oracle.NATIVE_CALLS
        if args.oracle_family == 'expression_profiles':
            record['original_expected'] = generated_expression_profiles_oracle.raw_observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_calls'] = generated_expression_profiles_oracle.NATIVE_CALLS
        if args.oracle_family == 'expression_runtime':
            record['original_expected'] = expression_runtime_oracle.raw_observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_calls'] = expression_runtime_oracle.NATIVE_CALLS
        record.update(oracle=str(args.oracle.resolve()), oracle_sha256=job.sha(args.oracle.read_bytes()),
                      oracle_source_sha256=job.sha(args.oracle_source.read_bytes()))
        if args.oracle_family == 'request_state':
            record['original_expected'] = request_state_observations(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_method_spellings'] = NATIVE_METHODS
        if args.oracle_family in ['generated_rollup', 'generated_rollup_execution']:
            original = (publication_observations if args.oracle_family == 'generated_rollup'
                        else publication_execution_observations)
            record['original_expected'] = original(
                oracle, reference_worker, args.oracle_source.read_bytes())
            record['native_method_spellings'] = generated_rollup_oracle.NATIVE_METHODS
            record['native_method_cases'] = (generated_rollup_oracle.PUBLICATION_METHODS
                if args.oracle_family == 'generated_rollup' else generated_rollup_oracle.EXECUTION_METHODS)

    def run(label, argv, env=None):
        result = job.run_owned(argv, cwd=ROOT, env=dict(os.environ) if env is None else env, timeout=args.timeout_seconds)
        record['steps'].append(dict(label=label, command=list(map(str, argv)),
            exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr))
        save()
        job.require(result.returncode == 0, 'Generated workflow failed: ' + label)
        return result.stdout

    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_generated_workflow_8_2_0_') as temporary:
            owned = Path(temporary)
            executable = owned / 'probe'
            link_flags = ['-fsanitize=address,undefined'] if args.profile == 'sanitize' else []
            run('current_cpp_compile', [*command, '-I' + str(library / 'include'),
                str(source), '-Wl,--start-group', *map(str, libraries), '-Wl,--end-group',
                *link_flags, '-pthread', '-ldl', '-lm', '-o', str(executable)])
            record['binary_sha256'] = job.sha(executable.read_bytes())
            record['binary_bytes_removed'] = executable.stat().st_size
            environment = dict(os.environ, TEAQL_LOG_ENDPOINT=str(owned / 'runtime.log'))
            if args.profile == 'sanitize':
                environment.update(ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',
                                   UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
            output = run('current_cpp_execute', [executable], environment)
            if oracle is not None and args.oracle_family == 'generated_checker_presentation':
                original_steps = [step for step in oracle['steps']
                                  if step['label'] == 'original_maintainer_probe']
                job.require(len(original_steps) == 1 and original_steps[0]['exit_code'] == 0,
                            'Require the exact successful original warning-producing execution')
                record['expected_warnings'] = generated_checker_presentation_oracle.warning_lines(
                    original_steps[0]['stderr'])
                record['actual_warnings'] = generated_checker_presentation_oracle.warning_lines(
                    record['steps'][-1]['stderr'])
                job.require(record['actual_warnings'] == record['expected_warnings'],
                            'Keep complete generated warning codes, order and multiplicity')
            record['diagnostics'] = (owned / 'runtime.log').read_text() if (owned / 'runtime.log').is_file() else ''
            if oracle is None:
                job.require(output == args.expected + '\n', 'The complete generated workflow did not finish')
            else:
                record['actual'] = job.strict_json(output)
                record['expected'] = expected_observation
                if args.oracle_family == 'business_id_sample':
                    record['comparison_actual'] = business_id_sample_oracle.comparison(record['actual'], record['expected'])
                    record['comparison_expected'] = record['expected']
                elif args.oracle_family == 'generated_top_n_default':
                    record['case_comparison'] = generated_top_n_default_oracle.comparison(record['actual'], record['expected'])
                    job.require(record['case_comparison']['equal'] is True,
                        'Complete provider-default Top-N graphs, physical SQL, metadata and safe logs differ')
                elif args.oracle_family == 'generated_top_n':
                    record['case_comparison'] = generated_top_n_oracle.comparison(record['actual'], record['expected'])
                    job.require(record['case_comparison']['equal'] is True,
                        'Complete generated Top-N graphs, physical SQL, metadata and safe logs differ')
                elif args.oracle_family == 'query_metadata_observer':
                    record['comparison_actual'] = query_metadata_observer_oracle.comparison(record['actual'])
                    record['comparison_expected'] = query_metadata_observer_oracle.comparison(record['expected'])
                    query_metadata_observer_oracle.compare(record['actual'], record['expected'])
                elif args.oracle_family == 'sample_info':
                    record['comparison_actual'] = sample_info_oracle.comparison(record['actual'], record['expected'])
                    record['comparison_expected'] = record['expected']
                elif args.oracle_family == 'generated_catalog_sample':
                    record['comparison_actual'] = generated_catalog_sample_oracle.comparison(record['actual'])
                    record['comparison_expected'] = generated_catalog_sample_oracle.comparison(record['expected'])
                    job.require(generated_catalog_sample_oracle.canonical(record['comparison_actual']) ==
                        generated_catalog_sample_oracle.canonical(record['comparison_expected']),
                        'Keep complete catalog/sample records exact after validating only real-clock instants')
                else:
                    job.require(record['actual'] == record['expected'],
                        'Complete original/current generated observations differ; no normalization is allowed')
            if oracle is not None and args.oracle_family == 'page_convenience':
                page_convenience_oracle.compare(record['actual'], record['expected'])
            if oracle is not None and args.oracle_family in ['request_execution', 'request_execution_quoted_fk']:
                request_execution_oracle.compare(record['actual'], record['expected'])
            if oracle is not None and args.oracle_family == 'business_id_lookups':
                business_id_lookups_oracle.compare(record['actual'], record['expected'])
            if oracle is not None and args.oracle_family == 'business_id_variants':
                business_id_variants_oracle.compare(record['actual'], record['expected'])
            if oracle is not None and args.oracle_family == 'expression_runtime':
                job.require(expression_runtime_oracle.canonical(record['actual']) ==
                    expression_runtime_oracle.canonical(record['expected']),
                    'Keep complete terminal records and JSON scalar types exact')
            if oracle is not None and args.oracle_family == 'expression_profiles':
                job.require(generated_expression_profiles_oracle.canonical(record['actual']) ==
                    generated_expression_profiles_oracle.canonical(record['expected']),
                    'Keep complete generated profile records and JSON scalar types exact')
            if oracle is not None and args.oracle_family == 'expression_sqlite':
                job.require(generated_expression_sqlite_oracle.canonical(record['actual']) ==
                    generated_expression_sqlite_oracle.canonical(record['expected']),
                    'Keep physical SQL, complete E values and JSON scalar types exact')
            if oracle is not None and args.oracle_family == 'generated_model_json':
                job.require(generated_model_json_oracle.canonical(record['actual']) ==
                    generated_model_json_oracle.canonical(record['expected']),
                    'Keep complete generated JSON outcomes and JSON scalar types exact')
            if oracle is not None and args.oracle_family == 'generated_model_json_sqlite':
                job.require(generated_model_json_sqlite_oracle.canonical(record['actual']) ==
                    generated_model_json_sqlite_oracle.canonical(record['expected']),
                    'Keep exact SQLite JSON, physical SQL and typed E outcomes')
            if oracle is not None and args.oracle_family in ['generated_json_configuration', 'generated_json_batch']:
                job.require(generated_json_extended_oracle.canonical(record['actual']) ==
                    generated_json_extended_oracle.canonical(record['expected']),
                    'Keep complete configured JSON and batch outcomes with exact scalar types')
            if oracle is not None and args.oracle_family in ['generated_checker', 'generated_checker_override']:
                job.require(generated_checker_oracle.canonical(record['actual']) ==
                    generated_checker_oracle.canonical(record['expected']),
                    'Keep every Checker callback, Context argument, value and finding exact')
            if oracle is not None and args.oracle_family == 'generated_graph_save':
                job.require(generated_graph_save_oracle.canonical(record['actual']) ==
                    generated_graph_save_oracle.canonical(record['expected']),
                    'Keep complete graph outcomes, plans, callbacks, Fix evidence, audits and storage exact')
            if oracle is not None and args.oracle_family == 'generated_checker_presentation':
                job.require(generated_checker_presentation_oracle.canonical(record['actual']) ==
                    generated_checker_presentation_oracle.canonical(record['expected']),
                    'Keep complete generated findings, native Debug and all wire profiles exact')
            if oracle is not None and args.oracle_family == 'generated_inherited_scoped_projection':
                job.require(generated_inherited_scoped_projection_oracle.canonical(record['actual']) ==
                    generated_inherited_scoped_projection_oracle.canonical(record['expected']),
                    'Keep complete trusted-root partial inherited records exact')
            if oracle is not None and args.oracle_family == 'generated_inherited_projection':
                job.require(generated_inherited_projection_oracle.canonical(record['actual']) ==
                    generated_inherited_projection_oracle.canonical(record['expected']),
                    'Keep complete inherited projection and integrated root rejection records exact')
            if oracle is not None and args.oracle_family == 'generated_inherited_checker':
                job.require(generated_inherited_checker_oracle.canonical(record['actual']) ==
                    generated_inherited_checker_oracle.canonical(record['expected']),
                    'Keep complete inherited Context Checker outcomes exact')
            if oracle is not None and args.oracle_family == 'generated_inherited_graph_prepared':
                job.require(generated_inherited_graph_prepared_oracle.canonical(record['actual']) ==
                    generated_inherited_graph_prepared_oracle.canonical(record['expected']),
                    'Keep complete prepared inherited graph and terminal records exact')
            if oracle is not None and args.oracle_family == 'generated_inherited_graph':
                job.require(generated_inherited_graph_oracle.canonical(record['actual']) ==
                    generated_inherited_graph_oracle.canonical(record['expected']),
                    'Keep complete inherited graph, configured read and terminal records exact')
            if oracle is not None and args.oracle_family in ['generated_sample_progress', 'generated_sample_progress_family_ids']:
                job.require(generated_sample_progress_oracle.canonical(record['actual']) ==
                    generated_sample_progress_oracle.canonical(record['expected']),
                    'Keep all inherited rows, reports/errors, SQL and exact sample Info message order')
            if oracle is not None and args.oracle_family in ['sample_workflows_execution', 'sample_workflows_automatic_schema', 'sample_workflows_state']:
                job.require(sample_workflows_oracle.canonical(record['actual']) ==
                    sample_workflows_oracle.canonical(record['expected']),
                    'Keep complete sample reports, physical state, failures and reference choices exact')
            if oracle is not None and args.oracle_family == 'sample_operands_runtime':
                job.require(sample_operands_runtime_oracle.canonical(record['actual']) ==
                    sample_operands_runtime_oracle.canonical(record['expected']),
                    'Keep complete operand sample, typed Q E, audit, SQL and post-close outcomes exact')
            if oracle is not None and args.oracle_family == 'custom_sample':
                job.require(custom_sample_oracle.canonical(record['actual']) ==
                    custom_sample_oracle.canonical(record['expected']),
                    'Keep complete custom hooks, plans, safe audits, SQL, errors and Context cleanup exact')
            if oracle is not None and args.oracle_family == 'constant_temporal':
                job.require(constant_temporal_oracle.canonical(record['actual']) ==
                    constant_temporal_oracle.canonical(record['expected']),
                    'Keep complete temporal values, independent clocks, Fix evidence, SQL and Context-close state')
            if oracle is not None and args.oracle_family in ['constant_variants_governance', 'constant_variants_governance_legacy_view']:
                job.require(constant_variants_governance_oracle.canonical(record['actual']) ==
                    constant_variants_governance_oracle.canonical(record['expected']),
                    'Preserve complete scalar values, governance plans, audit failures and post-close state')
            if oracle is not None and args.oracle_family == 'constant_id':
                job.require(constant_id_oracle.canonical(record['actual']) ==
                    constant_id_oracle.canonical(record['expected']),
                    'Preserve all constant identities, floors, errors and physical state after Context close')
            if oracle is not None and args.oracle_family == 'constant_metadata':
                job.require(constant_metadata_oracle.canonical(record['actual']) ==
                    constant_metadata_oracle.canonical(record['expected']),
                    'Keep all original metadata identity, rows, Q/E, errors, SQL and post-close state exact')
            if oracle is not None and args.oracle_family == 'constant_topology':
                job.require(constant_topology_oracle.canonical(record['actual']) ==
                    constant_topology_oracle.canonical(record['expected']),
                    'Keep every topology table, identifier, Q/E value, error, SQL entry and extension callback exact')
            if oracle is not None and args.oracle_family == 'generated_sample_types':
                job.require(generated_sample_types_oracle.canonical(record['actual']) ==
                    generated_sample_types_oracle.canonical(record['expected']),
                    'Keep every configured-type schema, physical value, report, error and SQL entry exact')
            if oracle is not None and args.oracle_family == 'generated_sample_fields':
                job.require(generated_sample_fields_oracle.canonical(record['actual']) ==
                    generated_sample_fields_oracle.canonical(record['expected']),
                    'Keep every complete sample row/report/error and admitted clock exact')
            if oracle is not None and args.oracle_family == 'generated_scalar_candidates':
                job.require(generated_scalar_candidates_oracle.canonical(record['actual']) ==
                    generated_scalar_candidates_oracle.canonical(record['expected']),
                    'Keep every scalar/temporal value, filter, SQL parameter, projection and JSON type exact')
            if oracle is not None and args.oracle_family == 'generated_nullable_candidates':
                job.require(generated_nullable_candidates_oracle.canonical(record['actual']) ==
                    generated_nullable_candidates_oracle.canonical(record['expected']),
                    'Keep every nullable candidate, optional getter, tree, NULL and stored scalar type exact')
            if oracle is not None and args.oracle_family == 'generated_candidates':
                job.require(generated_candidates_oracle.canonical(record['actual']) ==
                    generated_candidates_oracle.canonical(record['expected']),
                    'Keep all candidate values, loaded-state diagnostics, trees, storage and JSON scalar types exact')
            if oracle is not None and args.oracle_family == 'generated_business_id':
                job.require(generated_business_id_oracle.canonical(record['actual']) ==
                    generated_business_id_oracle.canonical(record['expected']),
                    'Keep complete Business-ID definitions and terminal observations exact')
            if oracle is not None and args.oracle_family == 'generated_outer_transaction':
                job.require(generated_outer_transaction_oracle.canonical(record['actual']) ==
                    generated_outer_transaction_oracle.canonical(record['expected']),
                    'Keep complete transaction outcomes, pending fields, versions, audits and retries exact')
            job.require(production == current_sources(), 'Production source changed during workflow execution')
            job.require(all(job.sha((ROOT / path).read_bytes()) == checksum
                for path, checksum in record['additional_production_sha256'].items()),
                'An additional matching owner changed during workflow execution')
            job.require(record['source_sha256'] == job.sha(source.read_bytes()), 'The maintained probe changed')
            job.require(support_hashes == {str(path.relative_to(ROOT)): job.sha(path.read_bytes())
                for path in support_sources}, 'A supporting observer source changed during execution')
            record['complete'] = True
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_directory_removed'] = owned is None or not owned.exists()
        save()


if __name__ == '__main__':
    main()
