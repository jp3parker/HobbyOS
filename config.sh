# Compatibility environment defaults for callers that source this file.
# Build rules and override precedence live in mk/config.mk; scripts use Make.
: "${HOST:=i686-elf}"
: "${MAKE:=make}"
: "${PYTHON:=python3}"
export HOST MAKE PYTHON
