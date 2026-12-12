#!/bin/sh
# SPDX-License-Identifier: MIT
# shellcheck enable=all
# shellcheck disable=SC2310 # no set -e: every failure is checked explicitly
# shellcheck disable=SC3043 # local is supported by dash and busybox sh

### Configuration

TOML2SH=${TOML2SH:-toml2sh}
TOML2SH_VERSION=${TOML2SH_VERSION:?TOML2SH_VERSION must be set}
DATA_DIR=$(cd "${0%/*}/data" && pwd) || exit 1

### Basic helpers

FAILURES=0

# Report a passed test
#
# 1: test name
pass() {
	echo "PASS: $1"
}

# Report a failed test
#
# 1: test name
# *: reason
fail() {
	local NAME="$1"
	shift
	echo "FAIL: ${NAME}: $*"
	FAILURES=$((FAILURES + 1))
}

### Setup

TMP_DIR=$(mktemp -d) || exit 1
trap 'rm -rf "${TMP_DIR}"' EXIT

### Advanced helpers

# Run toml2sh from the data directory, so that messages hold relative names
#
# Stdout, stderr and the exit status go to TMP_DIR/stdout, stderr and status.
#
# *: toml2sh arguments
run_toml2sh() {
	(cd "${DATA_DIR}" && "${TOML2SH}" "$@") \
		>"${TMP_DIR}/stdout" 2>"${TMP_DIR}/stderr"
	echo $? >"${TMP_DIR}/status"
}

# Check that the last run exited with a status
#
# 1: test name
# 2: expected status
check_status() {
	local STATUS
	STATUS=$(cat "${TMP_DIR}/status")
	[ "${STATUS}" = "$2" ] && return 0
	fail "$1" "exit status ${STATUS}, expected $2"
	return 1
}

# Check that an output of the last run matches a file
#
# 1: test name
# 2: stdout or stderr
# 3: expected content file, /dev/null for none
check_stream() {
	diff -u "$3" "${TMP_DIR}/$2" >"${TMP_DIR}/diff" && return 0
	fail "$1" "unexpected $2:"
	cat "${TMP_DIR}/diff"
	return 1
}

### Tests

# Check a successful conversion, and that sh can eval its output
#
# 1: test name, also the name of the expected output in DATA_DIR
# *: toml2sh arguments
test_output() {
	local NAME="$1"
	local OUTPUT
	shift
	run_toml2sh "$@"
	check_status "${NAME}" 0 || return
	check_stream "${NAME}" stdout "${DATA_DIR}/${NAME}.out" || return
	check_stream "${NAME}" stderr /dev/null || return
	OUTPUT=$(cat "${TMP_DIR}/stdout")
	if ! (eval "${OUTPUT}"); then
		fail "${NAME}" "sh cannot eval the output"
		return
	fi
	pass "${NAME}"
}

# Check a failure: an error message and nothing on stdout
#
# 1: test name, also the name of the expected message in DATA_DIR
# *: toml2sh arguments
test_error() {
	local NAME="$1"
	shift
	run_toml2sh "$@"
	check_status "${NAME}" 1 || return
	check_stream "${NAME}" stdout /dev/null || return
	check_stream "${NAME}" stderr "${DATA_DIR}/${NAME}.err" || return
	pass "${NAME}"
}

# Check a command line error: the help on stderr and nothing on stdout
#
# The error message itself comes from the C library, so it is not compared.
#
# 1: test name
# *: toml2sh arguments
test_usage_error() {
	local NAME="$1"
	shift
	run_toml2sh "$@"
	check_status "${NAME}" 1 || return
	check_stream "${NAME}" stdout /dev/null || return
	if ! grep -q '^Usage:$' "${TMP_DIR}/stderr"; then
		fail "${NAME}" "no help on stderr"
		return
	fi
	pass "${NAME}"
}

# Check an option that prints information on stdout and exits
#
# 1: test name
# 2: expected stdout file
# *: toml2sh arguments
test_info() {
	local NAME="$1"
	local EXPECTED="$2"
	shift 2
	run_toml2sh "$@"
	check_status "${NAME}" 0 || return
	check_stream "${NAME}" stdout "${EXPECTED}" || return
	check_stream "${NAME}" stderr /dev/null || return
	pass "${NAME}"
}

# Check the value a variable gets once sh evals the output for quoting.toml
#
# 1: variable name
# 2: expected value
test_value() {
	local NAME="quoting: $1"
	local OUTPUT
	local VALUE
	if ! OUTPUT=$(cd "${DATA_DIR}" && "${TOML2SH}" quoting.toml T); then
		fail "${NAME}" "toml2sh failed"
		return
	fi
	# The trailing "|" keeps the trailing newlines of the value.
	VALUE=$(eval "${OUTPUT}" && eval "printf '%s|' \"\${T_$1}\"")
	VALUE=${VALUE%|}
	if [ "${VALUE}" != "$2" ]; then
		fail "${NAME}" "got [${VALUE}], expected [$2]"
		return
	fi
	pass "${NAME}"
}

### Main

test_output example example.toml T
test_output example-export -e example.toml T
test_info long-export "${DATA_DIR}/example-export.out" --export example.toml T
test_output example-no-prefix example.toml ""
test_output tables tables.toml T
test_output types types.toml T
test_output keys keys.toml T
test_output arrays arrays.toml T
test_output empty empty.toml T
test_output empty-key empty-key.toml T
test_output digit-prefix digit.toml X
test_output underscores underscores.toml T
test_info underscores-prefix "${DATA_DIR}/underscores.out" underscores.toml T_

# shellcheck disable=SC2016 # the $ and backticks are meant literally
{
	test_value SINGLE "it's"
	test_value DOUBLE 'say "hi"'
	test_value DOLLAR '$HOME ${PATH} $(id)'
	test_value BACKTICK '`id`'
	test_value BACKSLASH 'C:\path\n'
	test_value NEWLINE 'line 1
line 2'
	test_value TRAILING_NEWLINE 'end
'
	test_value EMPTY ''
	test_value MIXED 'it'"'"'s $x `y` \z'
}

test_error nul nul.toml T
test_error collision collision.toml T
test_error count-collision count-collision.toml T
test_error underscore-collision underscore-collision.toml T
test_error invalid invalid.toml T
test_error missing missing.toml T
test_error bad-prefix empty.toml "A B"
test_error digit-start-prefix empty.toml 9

test_usage_error no-argument
test_usage_error no-prefix empty.toml
test_usage_error too-many-arguments empty.toml T T
test_usage_error bad-option -x empty.toml T
test_usage_error bad-long-option --bogus empty.toml T

test_info help "${DATA_DIR}/help.out" -h
test_info long-help "${DATA_DIR}/help.out" --help
echo "toml2sh ${TOML2SH_VERSION}" >"${TMP_DIR}/version.out"
test_info version "${TMP_DIR}/version.out" --version

[ "${FAILURES}" -eq 0 ] || exit 1
