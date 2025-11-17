#!/usr/bin/env bash

LOGIN=xhronpe00
# "dns" | "secret" | "snmp2otel"
BIN_NAME="secret"

STEP=1
DIR="$(pwd)/temp"

print_error () {
  echo -e "\e[34m[$STEP] \e[31mERROR:\e[0m $1"
}

print_success () {
  echo -e "\e[34m[$STEP] \e[32mSUCCESS:\e[0m $1"
}

print_info () {
  echo -e "\e[34m[$STEP] \e[33mINFO:\e[0m $1"
}

# Check if file exists
if [ ! -f "${LOGIN}.tar" ]; then
  print_error "${LOGIN}.tar was not found"
  exit 1
else
  print_success "${LOGIN}.tar exists"
fi
((STEP++))

#Create a temporary directory
print_info "Creating a temporary directory.."
mkdir -p "${DIR}"
cp "${LOGIN}.tar" "${DIR}"
((STEP++))

#Extract the archive
cd "${DIR}" && tar -xf "${LOGIN}.tar"
if [ $? -ne 0 ]; then
  print_error "Failed to extract archive"
  exit 1
else
  print_success "Extracted archive ${LOGIN}.tar"
  ls "${DIR}"
fi
((STEP++))

#Check essential file existence
if [ ! -f "${DIR}/Makefile" ]; then
  print_error "Makefile was not found"
  exit 1
else
  print_success "Makefile exists"
fi
((STEP++))

if [ ! -f "${DIR}/manual.pdf" ]; then
  print_error "manual.pdf was not found"
else
  print_success "manual.pdf exists"
fi
((STEP++))

if [ ! -f "${DIR}/secret.1" ]; then
  print_error "secret.1 was not found"
else
  print_success "secret.1 exists"
fi
((STEP++))

if [ ! -f "${DIR}/README" ]; then
  print_error "README was not found"
else
  print_success "README exists"
fi
((STEP++))

#Compilation
cd "${DIR}" && make > /dev/null
if [ $? -ne 0 ]; then
  print_error "Failed to compile"
  exit 1
else
  print_success "Compiled"
fi
((STEP++))

if [ ! -f "${DIR}/${BIN_NAME}" ]; then
  print_error "${BIN_NAME} binary file was not found"
  exit 1
else
  print_success "${BIN_NAME} binary file exists"
fi
((STEP++))

#Tests
cd "${DIR}" && make test > /dev/null
if [ $? -ne 0 ]; then
  print_info "make test has failed"
else
  print_success "make test works"
fi
((STEP++))
