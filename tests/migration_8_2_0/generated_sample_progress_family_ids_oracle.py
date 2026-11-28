"""Observe the explicitly configured original ID SPI; default-baseline adoption is separate."""
import copy

from generated_query_oracle import validate_binding
import generated_sample_progress_oracle as base
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_generated_sample_progress_family_ids_original_worker.json'
ORIGINAL_SHA256 = '55bef06c9921dae29393271790bb871b842b20f0a24ec74702df73052cae4e0f'
ADAPTER = '''struct FamilyIds<G>(G);
impl<G: teaql_runtime::InternalIdGenerator> teaql_runtime::InternalIdGenerator for FamilyIds<G> {
    fn generate_id(&self, entity:&str) -> Result<u64,teaql_runtime::RuntimeError> {
        self.0.generate_id(family_id_space(entity))
    }
    fn ensure_floor(&self, entity:&str, floor:u64) -> Result<(),teaql_runtime::RuntimeError> {
        self.0.ensure_floor(family_id_space(entity),floor)
    }
}
fn family_id_space(entity:&str)->&str {
    match entity {
        "academy"|"Academy"|"research_academy"|"ResearchAcademy"=>"School",
        _=>entity,
    }
}

'''


def source_transition(default, configured):
    job = load_worker()
    old = 'user_context.set_internal_id_generator(domain::DataServiceIdGenerator::from_executor(transport.clone()));'
    new = 'user_context.set_internal_id_generator(FamilyIds(domain::DataServiceIdGenerator::from_executor(transport.clone())));'
    job.require(default.count('fn observe(input:&Json)->Json {') == 1 and default.count(old) == 1,
                'Require the actual original Context assembly and observation entry')
    expected = default.replace('fn observe(input:&Json)->Json {', ADAPTER + 'fn observe(input:&Json)->Json {').replace(old, new)
    job.require(configured == expected, 'Only the declared public ID SPI adapter may differ from the default probe')


def raw_observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    job.require(job.sha(raw) == ORIGINAL_SHA256 and base.canonical(oracle) == base.canonical(job.strict_json(raw)),
                'Preserve the complete explicitly configured original experiment')
    default_raw = base.ORIGINAL.read_bytes()
    job.require(job.sha(default_raw) == base.ORIGINAL_SHA256, 'Retain the original default failure evidence')
    default = job.strict_json(default_raw)
    job.require(all(oracle[key] == default[key] for key in
        ['model_sha256', 'references_before', 'original_sources_before', 'configuration', 'native_metadata']),
        'Use identical unchanged SDK sources, model, runtime and metadata with the explicit public SPI')
    source_transition(default['maintainer_probe']['source'], source.decode())
    base.compiler_inputs(oracle)
    corpus, cases = base.fixtures()
    return base.observation_values(values, corpus, cases)


def observations(oracle, reference, source):
    result = copy.deepcopy(raw_observations(oracle, reference, source))
    for case in result['cases']:
        records = case['value'].pop('records')
        case['value']['messages'] = [record['message'] for record in records]
    return result


canonical = base.canonical
