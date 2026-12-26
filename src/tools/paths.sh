# The same as paths.py for shell scripts: . "<src/tools>/paths.sh" sets MAIN, PRIVATE and EXE. The script's own $0 says which checkout it is in.
MAIN=${PES_MAIN:-$(dirname "$(git -C "$(dirname "$0")" rev-parse --path-format=absolute --git-common-dir)")}
PRIVATE=${PES_PRIVATE:-$MAIN/private-reference}
EXE=${PES_EXE:-$MAIN/eFootball-PES-2021/eFootball PES 2021/PES2021.exe}
