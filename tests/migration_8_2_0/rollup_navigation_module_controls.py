"""Reject altered implementations, consumers and export preimages under -O."""
import base64
import gzip
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import rollup_navigation_module_inputs as c
import record_rollup_navigation_module as m


def main():
    m.production()
    saved = {key:getattr(c,key) for key in ['ROOT','PARENT','PREIMAGES','BASE']}
    count = 0
    with tempfile.TemporaryDirectory(prefix='teaql_navigation_module_controls_') as directory:
        owned = Path(directory)
        try:
            c.ROOT = owned
            c.PARENT = owned/'parent.json'
            c.PREIMAGES = owned/'preimages.json'
            c.BASE = owned
            module = owned/'teaql_core/src/lib.cppm'
            consumer = owned/'teaql_core/tests/rollup_navigation_lifetime_8_2_0_tests.cpp'
            other = owned/'function.cpp'
            module.parent.mkdir(parents=True)
            consumer.parent.mkdir(parents=True)
            body = b'using ::teaql::request::attach_facets;\nusing ::teaql::request::required_value;\n'
            actual = body.replace(b'attach_facets;',b'attach_facets;\nusing ::teaql::request::clear_rollup_navigation;')
            actual = actual.replace(b'required_value;',b'required_value;\nusing ::teaql::request::rollup_navigation_membership;')
            module.write_bytes(actual)
            other.write_bytes(b'void unchanged() {}\n')
            consumer.write_bytes(b'void consumer() {}\n')
            parent = {'production_sha256':{'teaql_core/src/lib.cppm':hashlib.sha256(body).hexdigest(),
                      'function.cpp':c.digest(other)},'acceptance_sha256':{
                      str(consumer.relative_to(owned)):c.digest(consumer)}}
            c.PARENT.write_text(json.dumps(parent))
            entry = {'sha256':hashlib.sha256(body).hexdigest(),
                     'gzip_base64':base64.b64encode(gzip.compress(body,mtime=0)).decode()}
            captured = {'parent_sha256':c.digest(c.PARENT),'inputs':{'teaql_core/src/lib.cppm':entry}}
            def save():
                c.PREIMAGES.write_text(json.dumps(captured))
            save()
            m.production()
            def reject(callback=m.production):
                nonlocal count
                try:
                    callback()
                except ValueError:
                    count += 1
                else:
                    raise ValueError('Forbidden module/function change was accepted')
            other.write_bytes(b'void changed() {}\n')
            reject()
            compiler_called = False
            original_run = m.subprocess.run
            def forbidden_compiler(*args,**kwargs):
                nonlocal compiler_called
                compiler_called = True
                raise RuntimeError('Compiler started for invalid source')
            try:
                m.subprocess.run = forbidden_compiler
                reject(m.main)
                c.require(not compiler_called,'Source admission must precede compilation')
            finally:
                m.subprocess.run = original_run
            other.write_bytes(b'void unchanged() {}\n')
            consumer.write_bytes(b'void different_consumer() {}\n')
            reject()
            consumer.write_bytes(b'void consumer() {}\n')
            captured['parent_sha256'] = 'wrong'
            save()
            reject()
            captured['parent_sha256'] = c.digest(c.PARENT)
            entry['sha256'] = 'wrong'
            save()
            reject()
            entry['sha256'] = hashlib.sha256(body).hexdigest()
            entry['gzip_base64'] = base64.b64encode(gzip.compress(b'wrong',mtime=0)).decode()
            save()
            reject()
            entry['gzip_base64'] = base64.b64encode(gzip.compress(body,mtime=0)).decode()
            save()
            for bad in [body,actual+b'using namespace unrelated;\n',actual.replace(b'attach_facets;',b'removed_original;')]:
                module.write_bytes(bad)
                reject()
            module.write_bytes(actual)
            m.production()
        finally:
            for key,value in saved.items():
                setattr(c,key,value)
    c.require(not owned.exists(),'Consumed module-control outputs survived')
    print(json.dumps({'imported_source_guards_rejected':count,'invalid_source_blocked_before_compilation':True,
                      'valid_exports_and_frozen_consumer_admitted':True,'optimized':bool(sys.flags.optimize)}))


if __name__=='__main__':
    main()
