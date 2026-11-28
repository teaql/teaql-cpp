#!/usr/bin/env python3
"""Exercise active module graph/catalog rejection through imported Python gates."""
import contextlib
import importlib.util
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[2]


def module(name):
    spec=importlib.util.spec_from_file_location(name,ROOT/"scripts"/(name+".py"))
    value=importlib.util.module_from_spec(spec);spec.loader.exec_module(value)
    return value


def call(gate, root):
    before_root,before_argv=gate.ROOT,sys.argv
    try:
        gate.ROOT=root;sys.argv=["imported_module_gate"]
        with contextlib.redirect_stdout(io.StringIO()):gate.main()
    finally:
        gate.ROOT=before_root;sys.argv=before_argv


def rejects(callback):
    try:
        callback()
    except SystemExit as error:
        if error.code!=0:return
    raise RuntimeError("A corrupt module graph/catalog was accepted")


def main():
    dependency=module("verify_module_dependencies");exports=module("verify_module_exports")
    graph={name:sorted(values) for name,values in dependency.PACKAGES.items()}
    if set(graph["teaql_core"])!={"teaql_memory","teaql_async"}:
        raise RuntimeError("The qualified Core stream dependency is missing")
    order=dependency.topological(graph)
    if order.index("teaql_async")>=order.index("teaql_core"):
        raise RuntimeError("The graph order violates Core's dependency")
    for bad in [{"a":["a"]},{"a":["b"],"b":["a"]},{"a":["missing"]}]:
        rejects(lambda:dependency.topological(bad))
    with tempfile.TemporaryDirectory(prefix="teaql_optional_module_controls_") as temporary:
        owned=Path(temporary);root=owned/"graph";root.mkdir()
        for package,imports in graph.items():
            header=root/package/"include/teaql"/(package+".hpp");header.parent.mkdir(parents=True);header.write_text("#pragma once\n")
            interface=root/package/"src/lib.cppm";interface.parent.mkdir(parents=True)
            interface.write_text("export module "+package+";\n"+"".join("export import "+name+";\n" for name in imports))
        call(dependency,root)
        core=root/"teaql_core/include/teaql/teaql_core.hpp"
        original=core.read_text()
        for content in [original+'#include <teaql/unknown.hpp>\n',
                        original+'#include <teaql/teaql_runtime.hpp>\n',
                        original+'#include <teaql/teaql_core.hpp>\n']:
            core.write_text(content);rejects(lambda:call(dependency,root));core.write_text(original)
        extra=root/"teaql_runtime/include/teaql/teaql_core.hpp";extra.write_text(original)
        rejects(lambda:call(dependency,root));extra.unlink()
        interface=root/"teaql_core/src/lib.cppm";original_interface=interface.read_text()
        for content in [original_interface.replace("export import teaql_async;\n", ""),
                        original_interface+"export import teaql_runtime;\n"]:
            interface.write_text(content);rejects(lambda:call(dependency,root))
        interface.write_text(original_interface);call(dependency,root)

        catalog_root=owned/"catalog";catalog_root.mkdir()
        catalog=json.loads((ROOT/"docs/module_exports.json").read_text())
        p=catalog_root/"docs/module_exports.json";p.parent.mkdir();p.write_text(json.dumps(catalog))
        for package,spaces in catalog["packages"].items():
            for relative in [package+"/src/lib.cppm","modules/tests/"+package+"_lookup.cpp"]:
                target=catalog_root/relative;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(ROOT/relative,target)
            for declarations in spaces.values():
                for declaration in declarations.values():
                    target=catalog_root/declaration["header"];target.parent.mkdir(parents=True,exist_ok=True);target.touch()
        lookup=catalog_root/"modules/tests/lookup.cpp";shutil.copyfile(ROOT/"modules/tests/lookup.cpp",lookup)
        call(exports,catalog_root)
        core_interface=catalog_root/"teaql_core/src/lib.cppm";original=core_interface.read_text()
        for content in [original.replace("using ::teaql::ObjectKey;\n", ""),
                        original.replace("export import teaql_async;\n", ""),
                        original.replace("export module teaql_core;", "export module wrong;")]:
            core_interface.write_text(content);rejects(lambda:call(exports,catalog_root))
        core_interface.write_text(original)
        isolated=catalog_root/"modules/tests/teaql_runtime_lookup.cpp";original=isolated.read_text()
        isolated.write_text(original.replace("using ::teaql::HttpCall;\n", ""));rejects(lambda:call(exports,catalog_root));isolated.write_text(original)
        catalog["packages"]["teaql_core"]["teaql"]["ObjectKey"]["header"]="missing.hpp";p.write_text(json.dumps(catalog));rejects(lambda:call(exports,catalog_root))
    import verify_optional_capability_install as installer
    installer.prepared_inputs(ROOT/"build_modules_native")
    with tempfile.TemporaryDirectory(prefix="teaql_optional_install_controls_") as temporary:
        owned=Path(temporary);prepared=owned/"modules/consumers";prepared.mkdir(parents=True)
        actual=ROOT/"build_modules_native/modules/consumers"
        for name in ["optional_http_capability_8_2_0_probe.cpp","optional_object_storage_8_2_0_probe.cpp","tests/parity/fixture_value.hpp"]:
            destination=prepared/name;destination.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(actual/name,destination)
        installer.prepared_inputs(owned)

        def rejects_prepared():
            try:installer.prepared_inputs(owned)
            except RuntimeError:return
            raise RuntimeError("A changed installed-consumer body was accepted")

        target=prepared/"optional_http_capability_8_2_0_probe.cpp";original=target.read_text()
        for content in [original.replace("import teaql_runtime;","import teaql_core;"),
                        original.replace("void check(","void changed_check("),
                        '#include <teaql/runtime.hpp>\n'+original]:
            target.write_text(content);rejects_prepared()
        target.write_text(original)
        target=prepared/"tests/parity/fixture_value.hpp";original=target.read_text()
        target.write_text(original+"\nvoid changed_helper();\n");rejects_prepared();target.write_text(original)
        target=prepared/"optional_object_storage_8_2_0_probe.cpp";original=target.read_text()
        target.write_text(original.replace("// TEAQL canonical consumer begin", "// wrong boundary"));rejects_prepared();target.write_text(original)
        installer.prepared_inputs(owned)
        bin_path=owned/"bin";bin_path.mkdir();marker=owned/"executed";fake=bin_path/"cmake"
        fake.write_text('#!/usr/bin/env python3\nfrom pathlib import Path\nPath('+repr(str(marker))+').write_text("executed")\n');fake.chmod(0o700)
        command=[sys.executable,*(["-O"] if sys.flags.optimize else []),str(ROOT/"tests/migration_8_2_0/verify_optional_capability_install.py"),"--build-dir",str(owned),"--report-directory",str(owned/"report")]
        result=subprocess.run(command,text=True,capture_output=True,timeout=15,env={**os.environ,"PATH":str(bin_path)+os.pathsep+os.environ.get("PATH","")})
        if result.returncode==0 or marker.exists() or (owned/"report").exists():
            raise RuntimeError("Invalid installed-producer input executed CMake or created evidence")
    print(json.dumps({"optimized":sys.flags.optimize,"invalid_topologies":3,"invalid_header_or_import_graphs":6,"invalid_catalogs_or_lookups":5,"invalid_prepared_consumer_inputs":5,"invalid_install_cli_before_execution":1,"valid_imported_gates":True,"owned_fixtures_removed":True}))


if __name__=="__main__":
    main()
