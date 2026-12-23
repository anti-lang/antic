# The messages of `anti check`, one case each.
# tests/runners/run_anti_messages.cmake states the form of a case.

set(check_manifest "[package]\nname = \"com.example\"\nversion = \"0.1.0\"\n")

# A wrong use of the command ends with 2, as `anti doc` ends, by R160 of
# "Rules of 2026-10-13" in docs/decisions.md.
anti_message(no_source STATUS 2
    FILES anti.toml "${check_manifest}" src/notes.txt "No module.\n"
    ARGS check --work "${WORK}/check" --runtime "${RUNTIME}"
    ERR "anti: no .anti file under src or test")
# Without --work the files of the run stand in the build directory of
# `[layout]`, by Q7 of "Answers of 2026-10-24" in docs/decisions.md. A
# file stands where that directory belongs.
anti_message(work_in_the_layout
    FILES anti.toml "${check_manifest}\n[layout]\nbuild = \"out\"\n"
          src/com/example/one.anti "//! One.\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n"
          out "A file where the build directory belongs.\n"
    ARGS check --runtime "${RUNTIME}"
    ERR "anti: out is a file where a directory belongs")
# Two modules that import each other have no order, by R125 of "Rules of
# 2026-10-13" in docs/decisions.md.
anti_message(modules_import_each_other
    FILES anti.toml "${check_manifest}"
          src/com/example/a.anti "//! The first.\n\nimport com.example.b;\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n"
          src/com/example/b.anti "//! The second.\n\nimport com.example.a;\n\n/// Two.\npub fn two() -> int\n{\n\treturn 2;\n}\n"
    ARGS check --work "${WORK}/check" --runtime "${RUNTIME}"
    ERR "anti: the imports form a cycle: com.example.a -> com.example.b -> com.example.a")
# The cycle is named from the first module the order left out, which
# here comes after one that the order took.
anti_message(modules_import_each_other_after_one_in_order
    FILES anti.toml "${check_manifest}"
          src/com/example/a.anti "//! The first.\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n"
          src/com/example/b.anti "//! The second.\n\nimport com.example.c;\n\n/// Two.\npub fn two() -> int\n{\n\treturn 2;\n}\n"
          src/com/example/c.anti "//! The third.\n\nimport com.example.b;\n\n/// Three.\npub fn three() -> int\n{\n\treturn 3;\n}\n"
    ARGS check --work "${WORK}/check" --runtime "${RUNTIME}"
    ERR "anti: the imports form a cycle: com.example.b -> com.example.c -> com.example.b")
# T463: the source directory and the test directory hold one module path,
# and a run would take either file of it.
anti_message(two_sources_of_one_module
    FILES anti.toml "${check_manifest}"
          src/com/example/util.anti "//! One.\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n"
          test/com/example/util.anti "//! Two.\n\n/// Two.\npub fn two() -> int\n{\n\treturn 2;\n}\n"
    ARGS check --work "${WORK}/check" --runtime "${RUNTIME}"
    ERR "anti: src/com/example/util.anti and test/com/example/util.anti both hold the module com.example.util")
# A source that does not parse has had its message, so the second file of
# the path is compared with none and the front end fails on it alone.
anti_message(second_source_of_one_module_does_not_parse
    FILES a/util.anti "//! One.\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n"
          b/util.anti "fn broken( -> int\n{\n\treturn 0;\n}\n"
    OUT "anti check: front end: 2 files, 1 target, 0 warnings, 1 failed"
    ARGS check --work "${WORK}/check" --runtime "${RUNTIME}" a/util.anti b/util.anti
    ERR "b/util.anti:1:12: error: expected identifier")
# --targets all runs the front end of every target on the files that
# parsed, so a file that does not parse fails once and is left out of
# the rest.
anti_message(front_end_all_targets_with_a_file_that_does_not_parse
    FILES anti.toml "${check_manifest}"
          src/com/example/broken.anti "//! A module.\n\n/// One.\npub fn one() -> int\n{\n\treturn );\n}\n"
          src/com/example/fine.anti "//! A module.\n\n/// Two.\npub fn two() -> int\n{\n\treturn 2;\n}\n"
    OUT "anti check: front end: 2 files, 6 targets, 0 warnings, 1 failed"
    ARGS check --targets all --work "${WORK}/check" --runtime "${RUNTIME}"
    ERR "src/com/example/broken.anti:6:9: error: expected an expression")

# A named file of any other suffix is no source, as antic refuses it.
anti_message(source_of_another_suffix
    FILES anti.toml "${check_manifest}" notes.txt "Notes.\n"
    OUT "anti check: front end: 1 file, 1 target, 0 warnings, 1 failed"
    ARGS check --work "${WORK}/check" --runtime "${RUNTIME}" notes.txt
    ERR "anti: notes.txt: expected a .anti file")

# [L-4]: the formatting class. Two files that each hold a line `anti fmt` writes
# otherwise are two findings.
anti_message(format_two_files
    FILES anti.toml "${check_manifest}"
          src/com/example/first.anti "//! A module.\n\n/// One.\npub fn one() -> int\n{\n  return 1;\n}\n"
          src/com/example/second.anti "//! A module.\n\n/// Two.\npub fn two() -> int\n{\n  return 2;\n}\n"
    OUT "anti check: front end: 2 files, 1 target, 0 warnings"
        "anti check: formatting: 2 files, 2 findings"
    ARGS check --work "${WORK}/check" --runtime "${RUNTIME}"
    ERR "src/com/example/first.anti:6:1: error: the line is not the one `anti fmt` writes"
        "src/com/example/second.anti:6:1: error: the line is not the one `anti fmt` writes")
# A file that goes on after the text `anti fmt` writes: the finding names
# the first line past it.
anti_message(format_empty_lines_at_the_end
    FILES anti.toml "${check_manifest}"
          src/com/example/long.anti "//! A module whose text ends with two empty lines.\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n\n\n"
    OUT "anti check: front end: 1 file, 1 target, 0 warnings"
        "anti check: formatting: 1 file, 1 finding"
    ARGS check --work "${WORK}/check" --runtime "${RUNTIME}"
    ERR "src/com/example/long.anti:8:1: error: the line is not the one `anti fmt` writes")
# A file that stops before the text `anti fmt` writes, here without its
# last newline: the finding names its last line.
anti_message(format_last_newline_missing
    FILES anti.toml "${check_manifest}"
          src/com/example/short.anti "//! A module whose text ends without its last newline.\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}"
    OUT "anti check: front end: 1 file, 1 target, 0 warnings"
        "anti check: formatting: 1 file, 1 finding"
    ARGS check --work "${WORK}/check" --runtime "${RUNTIME}"
    ERR "src/com/example/short.anti:7:1: error: the line is not the one `anti fmt` writes")

# A file of the length `anti fmt` writes with other bytes, here a list of
# direct imports that `anti fmt` sorts.
anti_message(format_same_length
    FILES anti.toml "${check_manifest}"
          src/com/example/sorted.anti "//! A module.\n\nimport anti.text.{equal, Builder};\n\n/// Whether the text of the builder is the one given.\npub fn same(b: *Builder, s: str) -> bool\n{\n\treturn equal(b.text(), s);\n}\n"
    OUT "anti check: front end: 1 file, 1 target, 0 warnings"
        "anti check: formatting: 1 file, 1 finding"
    ARGS check --work "${WORK}/check" --runtime "${RUNTIME}"
    ERR "src/com/example/sorted.anti:3:1: error: the line is not the one `anti fmt` writes")

# [TOOL-8]
# The front end and the formatting are the two steps, so what a doc comment
# holds says nothing: markup of every kind, a name of nothing, an `anti`
# block that does not compile and one that nothing closes. Neither does a
# `pub` item without a comment or a comment without an item.
anti_message(doc_comments_say_nothing
    STATUS 0
    FILES anti.toml "${check_manifest}"
          src/com/example/loud.anti "//! A module with <b> and **this**.\n\n/// # A heading\n///\n/// 1. `nowhere` of a list\n///\n/// ```anti\n/// let n = nothing_here();\n/// ```\n///\n/// ```anti\n/// return none;\npub fn one() -> int\n{\n\t/// No item follows.\n\treturn 1;\n}\n\npub fn two() -> int\n{\n\treturn 2;\n}\n"
    OUT "anti check: front end: 1 file, 1 target, 0 warnings"
        "anti check: formatting: 1 file"
    ARGS check --work "${WORK}/check" --runtime "${RUNTIME}")

# Fault injection: each case makes one call of the system fail in
# anti_faults, through the variable ANTI_FAULT of src/rt/fault.h. The
# work directory is relative, so the count of its directories is the same
# on every machine.
set(fault_library "//! The smallest library.\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
anti_message(fault_source_unread
    FILES anti.toml "${check_manifest}" src/com/example/one.anti "${fault_library}"
    FAULT open:6:EACCES
    OUT "anti check: front end: 1 file, 1 target, 0 warnings, 1 failed"
    ARGS check --work ../check --runtime "${RUNTIME}"
    ERR "anti: cannot read src/com/example/one.anti")
# The listing of a directory fails part of the way, platform_list_directory
# of the platform layer of antic.
anti_message(fault_listing_unread
    FILES anti.toml "${check_manifest}" src/com/example/one.anti "${fault_library}"
    FAULT read:6:EACCES
    ARGS check --work ../check --runtime "${RUNTIME}"
    ERR "anti: cannot read src")
# The kind of an entry and of the test directory, walk_entry and walk of
# files.c.
anti_message(fault_entry_unstated STATUS 2
    FILES anti.toml "${check_manifest}" src/com/example/one.anti "${fault_library}"
    FAULT stat:6:EACCES
    ARGS check --work ../check --runtime "${RUNTIME}"
    ERR "anti: cannot read src/com/example/one.anti")
anti_message(fault_test_directory_unstated
    FILES anti.toml "${check_manifest}" src/com/example/one.anti "${fault_library}"
    FAULT stat:7:EACCES
    ARGS check --work ../check --runtime "${RUNTIME}"
    ERR "anti: cannot read test")
# T153: the work directory, which anti check leaves without a message.
anti_message(fault_work_not_made
    FILES anti.toml "${check_manifest}" src/com/example/one.anti "${fault_library}"
    FAULT mkdir:2:EACCES
    ARGS check --work ../check --runtime "${RUNTIME}"
    ERR "anti: cannot make ../check")
# The source read again for the formatting, format_class of check.c.
anti_message(fault_format_source_unread
    FILES anti.toml "${check_manifest}" src/com/example/one.anti "${fault_library}"
    FAULT open:14:EACCES
    OUT "anti check: front end: 1 file, 1 target, 0 warnings"
        "anti check: formatting: 1 file, 1 finding"
    ARGS check --work ../check --runtime "${RUNTIME}"
    ERR "anti: cannot read src/com/example/one.anti")
# T153: the directory of the library file of the module under the work
# directory, unit_file of units.c, which front_end_class of check.c
# leaves without a message.
anti_message(fault_library_directory_not_made
    FILES anti.toml "${check_manifest}" src/com/example/one.anti "${fault_library}"
    FAULT mkdir:5:EACCES
    OUT "anti check: front end: 1 file, 1 target, 0 warnings, 1 failed"
    ARGS check --work ../check --runtime "${RUNTIME}"
    ERR "anti: cannot make ../check/com/example")
# The manifest, which names the source directory.
anti_message(manifest_no_toml
    FILES anti.toml "name = \n" src/com/example/one.anti "${fault_library}"
    ARGS check --work ../check --runtime "${RUNTIME}"
    ERR "anti: anti.toml is no TOML that anti reads")
# Without --runtime the check takes the runtime archive of the user's data
# directory, whose lib/ tells it from any other directory.
anti_message(runtime_of_the_data_directory STATUS 0
    FILES anti.toml "${check_manifest}" src/com/example/one.anti "${fault_library}"
    DIRECTORIES data/anti/lib
    ENV "XDG_DATA_HOME=${PROJECT}/data" "LOCALAPPDATA=${PROJECT}/data"
    OUT "anti check: front end: 1 file, 1 target, 0 warnings"
        "anti check: formatting: 1 file"
    ARGS check --work ../check)
