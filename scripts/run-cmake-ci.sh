#!/usr/bin/env bash
# Mirror the Release job in .github/workflows/cmake-build-test.yml.
set -eo pipefail

# Search for possibly problematic template definitions
{
    grep -rnE \
        --include='*.c' \
        --include='*.cxx' \
        --include='*.cpp' \
        'template[[:space:]]*<' src/ examples/ || [[ $? -eq 1 ]]
} |
while IFS=: read -r file line content
do
    echo "::warning file=${file},line=${line},title=Template in source file::Template declaration or definition found in source file"
done

# Activation runs the compiler packages' hooks and sets CONDA_PREFIX for CMake.
source /opt/conda/etc/profile.d/conda.sh
conda activate owplog-build

cmake --fresh -S . -B build \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$CONDA_PREFIX" \
    -DPython3_EXECUTABLE="$CONDA_PREFIX/bin/python" \
    -DOWPLOG_BUILD_TESTS=ON \
    -DOWPLOG_BUILD_SHARED_C_API=ON \
    -DOWPLOG_BUILD_FORTRAN=ON \
    -DOWPLOG_BUILD_E2E_EXAMPLES=ON \
    -DOWPLOG_BUILD_PYTHON_WHEEL=ON
cmake --build build --config Release --clean-first --parallel
echo "owplog built with a status code of ${?}"
echo "Now running unit tests..."
# The example runs after a successful build even if CTest fails. Capture both
# exit statuses so that either failure makes the container exit unsuccessfully.
test_status=0
ctest --test-dir build -C Release --output-on-failure --no-tests=error --verbose --timeout 60 >test_output.log 2>&1 || test_status=$?
echo "Tests ran. Now running the example application..."
example_status=0
start_time=$SECONDS

# TODO: Analyze the output of the example in order to make sure it is correct
OWPLOG_LIBRARY_PATH="$PWD/build" \
    timeout --kill-after=10s 5m ./build/examples/e2e/owplog_example || example_status=$?
elapsed_time=$(( SECONDS - start_time ))

if (( test_status == 0 ))
then
    echo "All tests passed"
else
    echo "Tests failed with the status code: $test_status"
    cat test_output.log
fi

if (( example_status == 0 ))
then
    echo "The example ran with no issues in ${elapsed_time}s"
else
    echo "The example failed with a status of ${example_status}"
fi

if [[ "${test_status}" != "0" ]] || [[ "${example_status}" != "0" ]]
then
    exit 1
fi
exit 0
