# Generate a portable object list for both R build systems.
set -eu
cd src
printf 'OBJECTS ='
for source in *.c readstat/*.c readstat/sas/*.c; do
    printf ' %s.o' "${source%.c}"
done
printf '\n'
