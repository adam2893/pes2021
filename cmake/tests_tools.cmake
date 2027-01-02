# Every address cited in FINDINGS.md has a name or a skip reason (skips with 77 when the db is not built).
pes_command_test(names_cover_findings SKIPS LABEL naming COMMAND ${PYTHON} -I ${CMAKE_SOURCE_DIR}/src/tools/check_names.py ${CMAKE_SOURCE_DIR})
# Optional Kuna wrapper: address gate and rejected-output check on synthetic records (no Kuna binary, no exe needed).
pes_command_test(kuna_dec_selfcheck SKIPS COMMAND ${PYTHON} -I ${CMAKE_SOURCE_DIR}/src/tools/kuna_dec.py --self-check)
pes_command_test(pesemu_relocated SKIPS LABEL naming TIMEOUT 600 COMMAND sh -c "${VENV_PYTHON}" ${CMAKE_SOURCE_DIR}/tests/tools/pesemu_relocated_test.py)
# VM input replayer grammar and stop logic (R1; runs the tool's own parser through pwsh, skips with 77 without pwsh).
pes_command_test(replay_input_parse SKIPS TIMEOUT 300 COMMAND ${PYTHON} -I ${CMAKE_SOURCE_DIR}/tests/tools/replay_input_parse_test.py)
# Mandatory cdb probe-script lint and push_probe.sh refusal (user decision "Session 139 closure").
pes_command_test(cdb_lint SKIPS TIMEOUT 120 COMMAND ${PYTHON} -I ${CMAKE_SOURCE_DIR}/tests/tools/cdb_lint_test.py)
pes_command_test(checkpoint SKIPS TIMEOUT 120 COMMAND ${PYTHON} -I ${CMAKE_SOURCE_DIR}/tests/tools/checkpoint_test.py)
pes_command_test(heavy SKIPS TIMEOUT 180 COMMAND ${PYTHON} -I ${CMAKE_SOURCE_DIR}/tests/tools/heavy_test.py)
