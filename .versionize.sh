#!/bin/sh
set -eu

usage() {
	cat <<'EOF'
Usage:
  .versionize.sh          # print resolved version and date
  .versionize.sh -i FILE  # replace __VERSION__/__DATE__ in FILE in-place
  .versionize.sh -r FILE  # render FILE to stdout with placeholders replaced
  .versionize.sh -c       # run "git archive --format=tar HEAD | grep VERSIONIZE"
EOF
}

SED=sed
DATE=$(date '+%Y-%m-%d')
VERSIONIZE='$Format:%(describe:tags=true)$'

case "$VERSIONIZE" in
	*'Format:'*)
		VERSIONIZE=$(git describe --tags --always --dirty 2>/dev/null || echo '')
		;;
	*'%(describe:'*)
		VERSIONIZE='$Format:%h$'
		;;
	*'tag:'*)
		VERSIONIZE=$(printf '%s' "$VERSIONIZE" |
			$SED -n 's/.*tag: \([^,)]*\).*/\1/p')
		;;
	*)
		true
		;;
esac

if echo "$VERSIONIZE" | grep -e "^v[0-9]\+\.[0-9.]\+.*$" >/dev/null 2>&1; then
	VERSIONIZE=$(echo "$VERSIONIZE" | $SED -n 's/v\(.*\)$/\1/p')
fi

if [ $# -eq 0 ]; then
	printf '%s %s\n' "$VERSIONIZE" "$DATE"
	exit
fi

while [ $# -gt 0 ]; do
	case "$1" in
		-i)
			shift
			FILE=$1
			$SED -I'' -e "s|__VERSION__|$VERSIONIZE|g" \
				-e "s|__DATE__|$DATE|g" "$FILE"
			exit
			;;
		-r)
			shift
			FILE=$1
			$SED -e "s|__VERSION__|$VERSIONIZE|g" \
				-e "s|__DATE__|$DATE|g" "$FILE"
			exit
			;;
		-c)
			if ! git archive --format=tar HEAD | grep -a VERSIONIZE; then
				printf 'VERSIONIZE marker not found\n' >&2
				exit 1
			fi
			exit
			;;
		*)
			usage >&2
			exit 1
			;;
	esac
done
