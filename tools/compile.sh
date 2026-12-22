#!/bin/sh
# Build antic, the anti tool and the runtime in one of five configurations.
#
#   ./c                  Debug build in build/host, the default
#   ./c release          Release build in build/release
#   ./c asan             Debug build under AddressSanitizer in build/asan
#   ./c ubsan            Debug build under both sanitizers in build/ubsan
#   ./c <config> test    build, then run the suite of that tree
#   ./c <config> fresh   configure the tree again before the build
#
#   ./c test changed [<base>] [modes]
#                        build in build/host and run the tests that the
#                        changes since <base>, HEAD by default, select:
#                        the tracked changes, staged and not, and the
#                        untracked files outside build/. A base such as
#                        origin/v2 takes in every commit since it
#   ./c test areas <area>... [modes]
#                        build in build/host and run the tests of the
#                        named areas of tests/test-areas.txt. Without an
#                        area it prints their names
#
# Both run one build of a program, the one with --memory-checks of a
# program of the matrix. The word modes runs the dev and the release build
# as well.
#
#   ./c coverage             build in build/coverage, run the suite and
#                            write the coverage report
#   ./c coverage part 1/3    the same with the suite in parts, one call per
#                            part. The first part removes the profiles of
#                            the run before, and the last writes the report
#                            from the profiles of every part
#   ./c coverage report      write the report again from the profiles on
#                            disk, and run no test
#
# A run of the suite writes build/coverage/commit.txt beside the report:
# the commit it measured, then clean, or modified when a file outside
# docs/, CLAUDE.md, README.md and CHANGELOG.md differed from that commit
# at either end of the run. A batch of coverage takes a clean run as its
# own before run when none of those files changed since, by answer 3 of
# "Answers of 2026-11-25" in docs/decisions.md.
#
# The coverage build instruments antic, anti, the unit tests and the
# runtime its programs link. Its suite leaves raw profiles in
# build/coverage/profiles, and the report is build/coverage/summary.txt,
# one row per file of src/antic, src/anti and src/rt, with the annotated
# sources in build/coverage/html. The status is that of the suite, and
# the report is written after a failing test as well.
# tools/coverage.cmake holds the flags and the directory.
#
# Each configuration is a preset of CMakePresets.json and builds in
# build/<preset>. host is the Debug build that CMakeLists.txt gives a tree
# without a build type. The first build of a tree configures it, which
# installs the pinned clang, the LLVM tools, the sysroots and raylib under
# build/deps. A later build configures again with fresh alone. The job
# count is the number of processors.
#
# tests/test-areas.txt maps each path to the areas of the tests a change
# of it selects, by the answer of 2026-12-22 in docs/v2-decisions.md.
# changed prints the areas, the number of tests of each and the paths that
# asked for it, and runs the tests with the unit tests and the guards of
# the repository. No change selects the whole suite, which ./c test runs.
# tests/test_areas.cmake reads the map and chooses the tests.
set -eu

root=$(cd "$(dirname "$0")" && pwd)
[ -f "$root/tools/version" ] || root=$(dirname "$root")
cd "$root"

preset=host
test=0
fresh=0
part=
report=0
after=
changed=0
base=HEAD
modes=OFF
asked=
for arg in "$@"; do
    if [ "$arg" = modes ]; then
        modes=ON
        continue
    fi
    if [ "$after" = areas ]; then
        asked="$asked $arg"
        continue
    fi
    if [ "$after" = part ]; then
        part=$arg
        after=
        continue
    fi
    if [ "$after" = changed ]; then
        base=$arg
        after=
        continue
    fi
    case "$arg" in
        debug|host) preset=host ;;
        release|asan|ubsan|coverage) preset=$arg ;;
        test) test=1 ;;
        changed) changed=1; test=1; after=changed ;;
        areas) changed=2; test=1; after=areas ;;
        fresh) fresh=1 ;;
        part) after=part ;;
        report) report=1 ;;
        -h|--help) sed -n '2,63p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "c: unknown argument $arg" >&2; exit 64 ;;
    esac
done
if [ "$after" = changed ] || [ "$after" = areas ]; then
    after=
fi
if [ "$changed" != 0 ] && [ "$preset" != host ]; then
    echo "c: test changed and test areas run the tests of build/host" >&2
    exit 64
fi
if [ "$changed" = 0 ] && [ "$modes" = ON ]; then
    echo "c: modes belongs to ./c test changed and ./c test areas" >&2
    exit 64
fi
if [ "$changed" = 1 ] && ! git rev-parse --verify --quiet "$base^{commit}" >/dev/null; then
    echo "c: test changed takes a commit, not $base" >&2
    exit 64
fi
if [ "$preset" != coverage ] && { [ -n "$part$after" ] || [ "$report" = 1 ]; }; then
    echo "c: part and report belong to ./c coverage" >&2
    exit 64
fi
number=1
parts=1
if [ -n "$part$after" ]; then
    number=${part%%/*}
    parts=${part#*/}
    case "$part" in
        [1-9]/[1-9]|[1-9]/[1-9][0-9]|[1-9][0-9]/[1-9][0-9]) ;;
        *) number=0 ;;
    esac
    if [ "$number" -lt 1 ] || [ "$number" -gt "$parts" ]; then
        echo "c: part takes <number>/<parts>, as in ./c coverage part 1/3" >&2
        exit 64
    fi
fi

jobs=$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)
tree="build/$preset"

# The map of the areas, which tests/test_areas.cmake names as well and
# the test test_areas holds to this spelling, and the script that reads
# it and the changed lines of a list of tests.
map=tests/test-areas.txt
areas_script=tests/test_areas.cmake

# Print the files of the tests of the tree, by the subdirs() line of each.
test_files() {
    dirs=$tree
    while [ -n "$dirs" ]; do
        next=
        for dir in $dirs; do
            echo "$dir/CTestTestfile.cmake"
            for sub in $(sed -n 's/^subdirs("\(.*\)")$/\1/p' "$dir/CTestTestfile.cmake"); do
                next="$next $dir/$sub"
            done
        done
        dirs=$next
    done
}

# Print the texts that name the path $1 of tests/ in a test file, the file
# and a file of its stem beside it, each before the characters that may
# end a word there. The test files spell the source directory as the
# tree's cache names it.
named_texts() {
    dir=${1%/*}
    file=${1##*/}
    stem=${file%%.*}
    for end in '"' ',' ';' ']'; do
        echo "$source/$1$end"
    done
    if [ -n "$stem" ]; then
        echo "$source/$dir/$stem."
    fi
}

# Print the texts that name a directory that holds the path $1, up to
# tests/.
named_directories() {
    dir=${1%/*}
    while :; do
        for end in '"' ',' ';' ']' '/"'; do
            echo "$source/$dir$end"
        done
        case "$dir" in */*) dir=${dir%/*} ;; *) break ;; esac
    done
}

# Print the tests whose command holds a text of the file $1.
named_tests() {
    grep -h -F -f "$1" $files |
        sed -n -e 's/^add_test("\([^"]*\)".*/\1/p' \
               -e 's/^set_tests_properties("\([^"]*\)".*/\1/p' |
        sort -u
}

words="$tree/changed-words.txt"
tied="$tree/changed-tied.txt"
if [ "$changed" != 0 ]; then
    mkdir -p "$tree"
    : > "$tied"
fi
if [ "$changed" = 2 ]; then
    known="$tree/changed-areas.txt"
    cmake -DSELECT=areas -DMAP="$map" -DOUT="$known" -P "$areas_script"
    if [ -z "$asked" ]; then
        cat "$known"
        exit 0
    fi
    for area in $asked; do
        if ! grep -q -x -F -e "$area" "$known"; then
            echo "c: $area is no area of $map, ./c test areas prints them" >&2
            exit 64
        fi
    done
    echo "asked$asked" > "$words"
fi
if [ "$changed" = 1 ]; then
    paths="$tree/changed-paths.txt"
    {
        git -c core.quotepath=false diff --name-only --no-renames "$base"
        git -c core.quotepath=false ls-files --others --exclude-standard
    } | grep -v '^build/' | sort -u > "$paths"
    cmake -DSELECT=words -DMAP="$map" -DPATHS="$paths" -DOUT="$words.all" \
        -P "$areas_script"
    : > "$words"
    named="$tree/changed-named.txt"
    : > "$named"
    listed="$tree/changed-listed.txt"
    : > "$listed"
    while read -r path word; do
        case "$word" in
            none) ;;
            named) echo "$path" >> "$named" ;;
            lines|cases) echo "$path $word" >> "$listed" ;;
            '') echo "c: no line of $map names $path, so it selects core"
                echo "$path core" >> "$words" ;;
            *) echo "$path $word" >> "$words" ;;
        esac
    done < "$words.all"
    echo "c: $(wc -l < "$paths" | tr -d ' ') changed paths since $base"
    if [ ! -s "$words" ] && [ ! -s "$named" ] && [ ! -s "$listed" ]; then
        echo "c: the changes select no test"
        exit 0
    fi
fi

if [ "$fresh" = 1 ] || [ ! -f "$tree/CMakeCache.txt" ]; then
    cmake --preset "$preset"
fi
# Print the commit of HEAD, then clean, or modified when a file outside
# docs/, CLAUDE.md, README.md and CHANGELOG.md differs from it.
measured_state() {
    git rev-parse HEAD
    if [ -n "$(git status --porcelain -- . ':!docs/' ':!CLAUDE.md' \
                   ':!README.md' ':!CHANGELOG.md')" ]; then
        echo modified
    else
        echo clean
    fi
}

if [ "$preset" = coverage ]; then
    status=0
    measured="$tree/commit.txt"
    if [ "$report" = 0 ]; then
        cmake --build --preset coverage -j "$jobs"
        # The profiles of an earlier run count for programs that have
        # changed since, so a run starts without them.
        if [ "$number" = 1 ]; then
            cmake --build --preset coverage --target coverage_clear
            rm -f "$measured"
            measured_state > "$measured.start"
        fi
        if [ "$parts" = 1 ]; then
            ctest --preset coverage -j "$jobs" || status=$?
        else
            total=$(ctest --preset coverage -N | sed -n 's/^Total Tests: //p')
            first=$(( (number - 1) * total / parts + 1 ))
            last=$(( number * total / parts ))
            echo "c: part $number of $parts, tests $first to $last of $total"
            ctest --preset coverage -j "$jobs" -I "$first,$last" || status=$?
        fi
    fi
    if [ "$number" = "$parts" ]; then
        cmake --build --preset coverage --target coverage_report
        # The run measured one commit when the tree stood at it at the
        # start of the first part and at the end of the last.
        if [ "$report" = 0 ]; then
            measured_state > "$measured.end"
            if [ -f "$measured.start" ] &&
               cmp -s "$measured.start" "$measured.end"; then
                mv "$measured.end" "$measured"
            else
                { git rev-parse HEAD; echo modified; } > "$measured"
                rm -f "$measured.end"
            fi
            rm -f "$measured.start"
            echo "c: $(tr '\n' ' ' < "$measured")in $measured"
        fi
    fi
    echo "c: coverage build in $tree"
    exit "$status"
fi
cmake --build --preset "$preset" -j "$jobs"
if [ "$changed" != 0 ]; then
    status=0
    files=$(test_files)
    source=$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$tree/CMakeCache.txt")
fi
if [ "$changed" = 1 ]; then
    # The tests that name a changed file of tests/, or a directory that
    # holds it when none names the file.
    texts="$tree/changed-texts.txt"
    while IFS= read -r path; do
        named_texts "$path" > "$texts"
        names=$(named_tests "$texts")
        if [ -z "$names" ]; then
            named_directories "$path" > "$texts"
            names=$(named_tests "$texts")
        fi
        if [ -z "$names" ]; then
            echo "c: no test names $path, so it selects core"
            echo "$path core" >> "$words"
        else
            echo "$names" | sed "s|^|$path |" >> "$tied"
        fi
    done < "$named"
    # The tests of the changed lines of a list of tests and of
    # tests/CMakeLists.txt.
    while read -r path word; do
        diff="$tree/changed-$word.diff"
        tests="$tree/changed-$word.txt"
        git -c core.quotepath=false diff -U0 --no-renames "$base" -- "$path" \
            > "$diff"
        if [ "$word" = lines ]; then
            ctest --preset host -N |
                sed -n 's/^ *Test *#[0-9]*: //p' > "$tree/changed-names.txt"
            cmake -DSELECT=lines -DDIFF="$diff" \
                -DNAMES="$tree/changed-names.txt" -DOUT="$tests" \
                -P "$areas_script"
        elif git show "$base:$path" > "$tree/changed-old.txt" 2>/dev/null; then
            ctest --preset host --show-only=json-v1 > "$tree/changed-tests.json"
            cmake -DSELECT=cases -DDIFF="$diff" -DOLD="$tree/changed-old.txt" \
                -DNEW="$source/$path" -DJSON="$tree/changed-tests.json" \
                -DOUT="$tests" -P "$areas_script"
        else
            echo "area core" > "$tests"
        fi
        if grep -q -x 'area core' "$tests"; then
            echo "c: a changed line of $path ties to no test, so it selects core"
            echo "$path core" >> "$words"
        fi
        sed -n "/^area /!s|^|$path |p" "$tests" >> "$tied"
    done < "$listed"
fi
if [ "$changed" != 0 ]; then
    # antic_test_area() of tests/test_areas.cmake wrote the tests of each
    # directory with their labels beside its test file. ctest reads the
    # chosen names from the build tree, so their path is whole.
    lists=
    for file in $files; do
        file=${file%/*}/test-areas-tests.txt
        if [ -f "$file" ]; then
            lists="$lists,$file"
        fi
    done
    every=unit,repo
    if [ "$changed" = 2 ]; then
        every=
    fi
    chosen="$tree/changed-tests.txt"
    cmake -DSELECT=tests -DLISTS="${lists#,}" -DWORDS="$words" \
        -DTIED="$tied" -DMODES="$modes" -DBASE="$every" -DOUT="$chosen" \
        -DREPORT="$tree/changed-report.txt" -P "$areas_script"
    sed 's/^/c: /' "$tree/changed-report.txt"
    echo "c: $(wc -l < "$chosen" | tr -d ' ') tests"
    if [ -s "$chosen" ]; then
        ctest --preset host -j "$jobs" --tests-from-file "$root/$chosen" ||
            status=$?
    fi
    echo "c: $preset build in $tree"
    exit "$status"
fi
if [ "$test" = 1 ]; then
    ctest --preset "$preset" -j "$jobs"
fi
echo "c: $preset build in $tree"
