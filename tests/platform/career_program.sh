#!/bin/sh
# The career program from outside: every command is typed once, saves survive the end of the program, and nonsense is refused with a reason.
# usage: career_program.sh <pes_host> <data folder> <empty working folder>
HOST=$1; DATA=$2; W=$3; rm -rf "$W"; mkdir -p "$W" || exit 1; fails=0
play() { "$HOST" --data "$DATA" --career --saves "$W/saves" --script "$1" > "$2" 2>&1; }
has() { grep -qE -- "$2" "$1" || { echo "missing in $1: $2"; fails=$((fails + 1)); }; }
not() { ! grep -qE -- "$2" "$1" || { echo "unexpected in $1: $(grep -m1 -E -- "$2" "$1")"; fails=$((fails + 1)); }; }

cat > "$W/first.txt" <<'S'
next
clubs united
managers
new 101 seed=5 seed2=6 budget=9
new 101 seed=5 seed2=6 colour=red
new nowhere at all
new 101 seed=5 seed2=6 name="A. Person"
help
status
squad
find silva
table
competitions
fixtures 3
match
results
news
finances
budgets
budgets 1
budgets 1
budgets 8
objectives
offers
scouts
jobs
scout 2 on group=forwards position=CF area=brazil by=developing budget=ignore
scout 2 position=GK
scout 9
scouts
accept b1
end s1
refuse r1
counter b1 fee=1000
exercise 1
take 1
drop club
drop everything
answer 1
flutter
hour
go 2001-01-01
go tomorrow
save 3
check
saves
quit
S
play "$W/first.txt" "$W/first.out"; [ $? = 0 ] || { echo "the first session failed"; fails=$((fails + 1)); }
has "$W/first.out" '^Refused: no career is open'
has "$W/first.out" '^Refused: budget: 0 to 4'
has "$W/first.out" '^Refused: new has no setting "colour"'
has "$W/first.out" '^Refused: which club'
has "$W/first.out" 'A\. Person, manager of '
has "$W/first.out" 'scout 2 on +group=forwards position=CF area=brazil by=developing budget=ignore'
has "$W/first.out" '^Refused: that position is not in the group'
has "$W/first.out" '^Refused: which scout'
has "$W/first.out" '^Refused: there are no talks b1'
has "$W/first.out" '^Refused: no scene waits'
has "$W/first.out" '^Refused: no command "flutter"'
has "$W/first.out" '^Refused: this is no transfer deadline day'
has "$W/first.out" '^Refused: that day is over'
has "$W/first.out" 'is no date; write it as'
has "$W/first.out" '^Saved in slot 3'
has "$W/first.out" 'kick-off [0-9]+:[0-9][0-9], [A-Z]'
has "$W/first.out" '^  GK  .* [0-9]+ +[0-4] +[0-9]+'
has "$W/first.out" 'A stand-in decides it, not the match engine'
not "$W/first.out" '^Failed:|\[text |team [0-9]+ |player [0-9]+ '

# Another process: the same career, the same fingerprint of the part a save keeps, and the old save after a second one.
MARK=$(grep -A1 '^> status' "$W/first.out" | tail -1)
MAN=$(awk '/^> squad/{f=1} f && /^  #/{sub("#","",$1); print $1; exit}' "$W/first.out")
cat > "$W/second.txt" <<S
load 4
load 3
status
player $MAN
train $MAN
train $MAN 0
train $MAN shooting=3 speed=2
train $MAN shooting=6
player $MAN
skill $MAN
skill $MAN 500
skill $MAN off
shirt
shirt $MAN 77
shirt $MAN
shirt
favourites $MAN
favourites $MAN
favourites
favourites $MAN off
favourites $MAN off
list $MAN transfer above
list $MAN off
renew $MAN
buy $MAN
quit
save
saves
load 3 previous
status
delete 3
delete 3 sure=yes
load 3 sure=yes
unported
quit sure=yes
S
play "$W/second.txt" "$W/second.out"; [ $? = 0 ] || { echo "the second session failed"; fails=$((fails + 1)); }
has "$W/second.out" '^Failed: save file: the slot is empty'
[ "$(grep -A1 '^> status' "$W/second.out" | sed -n 2p)" = "$MARK" ] || { echo "the loaded career differs: $MARK"; fails=$((fails + 1)); }
[ "$(grep -A1 '^> status' "$W/second.out" | tail -1)" = "$MARK" ] || { echo "the previous save differs"; fails=$((fails + 1)); }
has "$W/second.out" 'training: .* 3, .* 2'
has "$W/second.out" '^Refused: there are five points to give'
has "$W/second.out" '^Refused: no such skill'
has "$W/second.out" '^Refused: a favourite plays for you'
has "$W/second.out" ' has the number 77\.'
has "$W/second.out" "^   77  #$MAN "
has "$W/second.out" '^Refused: shirt <player> <number>'
has "$W/second.out" 'from tomorrow on'
has "$W/second.out" 'abilities: Offensive Awareness [0-9]+'
has "$W/second.out" '^Refused: he plays for you'
has "$W/second.out" '^Refused: the open career has changed'
has "$W/second.out" '^Refused: delete <slot> sure=yes'
has "$W/second.out" '^Slot 3 is empty'
not "$W/second.out" '\[text '

# Talks from the offer to their end, as the examples of docs/career-program.md have them.
cat > "$W/talks.txt" <<'S'
chance 1
new 101 seed=1 seed2=7
buy fabio silva
next
answer 2
answer 1
answer 1
next
buy fábio silva
loan 3246 option=yes
loan 3246
buy 3246 exchange=pepe
finances
renew pepe
renew xhaka
accept r1
end b1
refuse r2
end r1
next 3
headlines
objectives
accept b2
next
exercise leandro silva
exercise 3246
next 2
answer 2
player 3246
ask 100
take 100
drop nation
exit
exit sure=yes
S
play "$W/talks.txt" "$W/talks.out"; [ $? = 0 ] || { echo "the talks failed"; fails=$((fails + 1)); }
has "$W/talks.out" '^  The talks about FÁBIO SILVA are over'
has "$W/talks.out" 'the player: agrees to contract until 2022-08-31'
has "$W/talks.out" 'b2  LEANDRO SILVA: agreed: "accept" makes it final'
has "$W/talks.out" 'b2  LEANDRO SILVA: settled'
has "$W/talks.out" '^Refused: the other side has not agreed'
has "$W/talks.out" '^Refused: exercise: the buy-out is agreed already'
has "$W/talks.out" '^  #[0-9]+ .* LEANDRO SILVA .* ARSENAL'
has "$W/talks.out" '^Asked\. The answer comes on '
# A second offer beside open talks about the same player (play test of 27 December 2026: two loans of one player were both carried out).
[ "$(grep -c 'talks about him are open already' "$W/talks.out")" = 2 ] || { echo "a second offer for one player was not refused"; fails=$((fails + 1)); }
[ "$(grep -cE '^  #[0-9]+ .* LEANDRO SILVA .* ARSENAL' "$W/talks.out")" = 1 ] || { echo "the player is not in the squad once"; fails=$((fails + 1)); }
has "$W/talks.out" '^  LEANDRO SILVA is your player now'
not "$W/talks.out" '^  b4 '
has "$W/talks.out" '^  open +(finish|win|earn|reach|stay|get|beat|do not) '
has "$W/talks.out" '^Refused: the open career has changed'
not "$W/talks.out" '\?: |DummyJudge|no command "exit"'
has "$W/talks.out" '^Refused: .* makes you no offer'
not "$W/talks.out" '\[text |competition 65535|Chapter $'

# Mail older than the last 20 (play test of 27 December 2026: nothing said how to open it): half a year by "go", then every letter by its number. Each mail
# that was announced is in the box, and there is none beyond the last. The order: tests/game/mailbox_test.cpp.
{ printf '%s\n' 'chance 1' 'new 101 seed=1 seed2=7'; i=0; while [ $i -lt 45 ]; do printf '%s\n' 'go 2021-01-15' 'answer 1'; i=$((i + 1)); done
  echo news; i=1; while [ $i -le 130 ]; do echo "news $i"; i=$((i + 1)); done; echo 'exit sure=yes'; } > "$W/mail.txt"
play "$W/mail.txt" "$W/mail.out"; [ $? = 0 ] || { echo "the session with much mail failed"; fails=$((fails + 1)); }
N=$(sed -n 's/^  [0-9]* older ones: "news 21" to "news \([0-9]*\)"$/\1/p' "$W/mail.out")
[ "${N:-0}" -gt 20 ] && [ "$N" -lt 128 ] || { echo "no older mail to test with: ${N:-none}"; fails=$((fails + 1)); N=20; }
sed -n 's/^  Mail: //p' "$W/mail.out" | sort > "$W/mail.want"
awk '/^> news [0-9]/ {getline; if (!/^Refused/) {sub(/^[-0-9]*  /, ""); print}}' "$W/mail.out" | sort > "$W/mail.got"
[ -s "$W/mail.want" ] && [ -z "$(comm -23 "$W/mail.want" "$W/mail.got")" ] && [ "$(wc -l < "$W/mail.got")" -eq "$N" ] || { echo "a mail that came is not in the box: $W/mail.want, $W/mail.got"; fails=$((fails + 1)); }
[ "$(grep -c '^Refused: there is no mail' "$W/mail.out")" = $((130 - N)) ] || { echo "a letter beyond the last was not refused"; fails=$((fails + 1)); }

# The test view of the next match: it shows the elevens "match" shows, gives each player his own abilities, leaves the career alone, and a script passes
# over it when nobody is at the window.
printf '%s\n' 'chance 3' 'new 101 seed=5 seed2=6' check match view 'view frames=0' 'view frames=54' check 'exit sure=yes' > "$W/view.txt"
play "$W/view.txt" "$W/view.out"; [ $? = 0 ] || { echo "the session with the test view failed"; fails=$((fails + 1)); }
has "$W/view.out" '^The test view needs somebody at the window'
has "$W/view.out" '^Refused: frames: 1 to 1000'
has "$W/view.out" 'It decides nothing: "next" plays the match as before'
has "$W/view.out" '^Left after 11 seconds. Its report is not used: a match that was broken off'
[ "$(grep -cE '^[0-9a-f]{16}$' "$W/view.out")" = 2 ] && [ "$(grep -E '^[0-9a-f]{16}$' "$W/view.out" | uniq | wc -l)" -eq 1 ] || { echo "the test view changed the career"; fails=$((fails + 1)); }
awk '/^> view$/ {exit} /^  [A-Z]+ +.* +[0-9]+ +[0-4] +[0-9]+( |$)/ {sub(/ +[0-9]+ +[0-4] +[0-9]+( .*)?$/, ""); print}' "$W/view.out" > "$W/match.eleven"
awk '/^> view frames=54$/ {f = 1; next} /^Abilities as/ {exit} f && /^  [A-Z]+ /' "$W/view.out" > "$W/view.eleven"
[ "$(wc -l < "$W/match.eleven")" -ge 11 ] && cmp -s "$W/match.eleven" "$W/view.eleven" || { echo "the test view shows other elevens than match: $W/match.eleven, $W/view.eleven"; fails=$((fails + 1)); }
# "  NAME, speed 78, acceleration 81: 7.02 m in 54 frames": the fastest gets farther than the slowest.
sed -n 's/^  .*, speed \([0-9]*\), acceleration \([0-9]*\): \([0-9.]*\) m in 54 frames$/\1 \2 \3/p' "$W/view.out" |
  awk '{s = $1 + $2} NR == 1 || s > hi {hi = s; far = $3} NR == 1 || s < lo {lo = s; near = $3} END {exit !(NR == 11 && hi > lo && far > near)}' || { echo "the abilities do not reach the players"; fails=$((fails + 1)); }

# Tactics: two sets of three formations with eleven places, six takers who belong to the squad; looking changes nothing.
# The game plan: every change typed once; each refused one leaves the career as it was; the plan is there again after saving and loading.
cat > "$W/plan.txt" <<'S'
new 101 seed=5 seed2=6
check
plan help
plan swap 1 41
plan place 1 cf 40 52
plan instruct 3 14
plan load 1
check
plan
plan store 1
plan fluid on
plan list 5 formation=2
plan style 1 tactics=2
plan switch 2 off
plan slider 3 4
plan instruct 1 10
plan instruct 1 9
plan place 11 cf 40 52
plan swap 2 3
plan support 1 3
plan auto form
plan choose ability
plan store 2
plan
tactics
save 4
load 4 sure=yes
plan
tactics
plan load 1
plan default
quit sure=yes
S
play "$W/plan.txt" "$W/plan.out"; [ $? = 0 ] || { echo "the session with the game plan failed"; fails=$((fails + 1)); }
# Refused changes leave the fingerprint alone. A saved career does not hold the random generators, so after loading the plan itself is compared.
grep -E '^[0-9a-f]{16}$' "$W/plan.out" > "$W/plan.checks"
[ "$(wc -l < "$W/plan.checks")" -eq 2 ] && [ "$(sort -u "$W/plan.checks" | wc -l)" -eq 1 ] || { echo "the checks of the game plan: $W/plan.checks"; fails=$((fails + 1)); }
awk -v want=2 '/^> /{f = 0} /^> plan$/{f = ++n == want} f' "$W/plan.out" > "$W/plan.saved"; awk -v want=3 '/^> /{f = 0} /^> plan$/{f = ++n == want} f' "$W/plan.out" > "$W/plan.loaded"
[ "$(wc -l < "$W/plan.saved")" -gt 20 ] && cmp -s "$W/plan.saved" "$W/plan.loaded" || { echo "the loaded game plan differs: $W/plan.saved $W/plan.loaded"; fails=$((fails + 1)); }
awk '/^> /{f = 0} /^> tactics$/{f = 1; print "-"} f' "$W/plan.out" | awk '/^-$/{n++; next} {print > ("'"$W"'/plan.sets" n)}'
cmp -s "$W/plan.sets1" "$W/plan.sets2" || { echo "the loaded tactics differ: $W/plan.sets1 $W/plan.sets2"; fails=$((fails + 1)); }
[ "$(grep -c '^Refused' "$W/plan.out")" -eq 6 ] || { echo "other refusals of the game plan than expected: $W/plan.out"; fails=$((fails + 1)); }
has "$W/plan.out" '^  support: 3 0 0 0 0, eleven chosen: 4; fluid: 1 0 0$'
# The page's own choice of the eleven and the bench, filmed in the original (31 December 2026, the same club on the first day; all three ways gave this).
printf '%s\n' 'new 174 seed=5 seed2=6' 'plan choose any' 'quit sure=yes' > "$W/choice.txt"
play "$W/choice.txt" "$W/choice.out"
CHOICE=$(sed -E 's/ +captain$//' "$W/choice.out" | sed -nE 's/^ +([0-9]+) .* ([^ ]+)$/\1 \2/p' | awk '$1 < 24 {printf "%s ", $2}')
[ "$CHOICE" = "CROMBRUGGE SANNEH KOMPANY MURILLO COBBAUT SAMBI KUMS SAELEMAEKERS AMUZU VLAP DIMATA DIDILLON KANA VRANJES LAWRENCE NAJAR DEWAELE TREBEL NASRI VERSCHAEREN BAKKALI JOVELJIĆ ROOFE " ] || { echo "another line-up than the original: $CHOICE"; fails=$((fails + 1)); }
printf '%s\n' 'new 101 seed=5 seed2=6' check squad tactics 'tactics united' check 'exit sure=yes' > "$W/tactics.txt"
play "$W/tactics.txt" "$W/tactics.out"; [ $? = 0 ] || { echo "the session with the tactics failed"; fails=$((fails + 1)); }
awk '/^> tactics$/ {f = 1; next} /^> / {f = 0} f' "$W/tactics.out" > "$W/tactics.own"
[ "$(grep -cE '^    formation [1-3]:( [A-Z]+ [0-9]+/[0-9]+,?){11}$' "$W/tactics.own")" = 9 ] || { echo "not nine formations of eleven places: $W/tactics.own"; fails=$((fails + 1)); }
[ "$(grep -cE '^    role [1-6]: ' "$W/tactics.own")" = 6 ] && not "$W/tactics.own" '^    role [1-6]: nobody'
sed -n 's/^    role [1-6]: //p' "$W/tactics.own" | while read -r who; do awk '/^> squad$/ {f = 1; next} /^> / {f = 0} f' "$W/tactics.out" | grep -qF -- "$who" || echo "$who"; done > "$W/tactics.strangers"
[ ! -s "$W/tactics.strangers" ] || { echo "a taker is not in the squad: $W/tactics.strangers"; fails=$((fails + 1)); }
[ "$(grep -cE '^[0-9a-f]{16}$' "$W/tactics.out")" = 2 ] && [ "$(grep -E '^[0-9a-f]{16}$' "$W/tactics.out" | uniq | wc -l)" -eq 1 ] || { echo "looking at the tactics changed the career"; fails=$((fails + 1)); }

# The end of a contract: only with the word for it, and the player is gone then.
printf '%s\n' 'new 101 seed=5 seed2=6' 'release xhaka' 'release xhaka sure=yes' 'release xhaka sure=yes' squad 'exit sure=yes' > "$W/release.txt"
play "$W/release.txt" "$W/release.out"; [ $? = 0 ] || { echo "the session with the release failed"; fails=$((fails + 1)); }
awk '/^> squad$/ {f = 1; next} /^> / {f = 0} f' "$W/release.out" > "$W/release.squad"
[ "$(grep -c '^Done' "$W/release.out")" = 1 ] || { echo "not one release: $W/release.out"; fails=$((fails + 1)); }
has "$W/release.squad" 'LENO'
not "$W/release.squad" 'XHAKA'

# The general settings of a career that has begun: two of them change and stay changed; what was fixed at the start is refused.
printf '%s\n' 'new 101 seed=5 seed2=6' settings 'settings minutes=11 stops=never' settings 'settings currency=euro' 'exit sure=yes' > "$W/settings.txt"
"$HOST" --data "$DATA" --career --saves "$W/settings" --script "$W/settings.txt" > "$W/settings.out" 2>&1
[ "$(grep -c ' minutes=11 .* stops=never' "$W/settings.out")" = 2 ] || { echo "the settings of a running career did not change: $W/settings.out"; fails=$((fails + 1)); }
has "$W/settings.out" '^Refused: settings has no setting "currency"'

# No command of the list is left out of these scripts.
for c in $(sed -n '/^> help/,/^> status/s/^  \([a-z][a-z]*\) .*/\1/p' "$W/first.out"); do
  grep -qE "^$c( |$)" "$W"/*.txt || { echo "no script types \"$c\""; fails=$((fails + 1)); }
done

# The log of a typed session, here through a pipe: the career begins by chance, a second session carries on, and both logs typed in again give the same.
T="$W/typed"; mkdir -p "$T"
typed() { "$HOST" --data "$DATA" --career --saves "$T" > "$1" 2>&1; }
printf '%s\n' 'chance 7' 'new 101 name="A. Person"' '# a note of the player' 'next 3' 'answer 1' 'answer 1' 'answer 1' 'view frames=5' "list $MAN transfer" 'accept b1' 'nonsense' 'next 2' 'save 2' 'next' | typed "$W/typed1.out" || { echo "typed session 1 failed"; fails=$((fails + 1)); }
printf '%s\n' 'load 2' 'next 2' 'save' 'quit' | typed "$W/typed2.out" || { echo "typed session 2 failed"; fails=$((fails + 1)); }
set -- "$T"/log_*.txt
[ $# = 2 ] || { echo "$# logs instead of 2"; fails=$((fails + 1)); }
i=0; for log; do i=$((i + 1))
  "$HOST" --data "$DATA" --career --saves "$W/again" --script "$log" > "$W/again$i.out" 2>&1 || { echo "log $i gives another career"; fails=$((fails + 1)); }
done
[ "$(ls "$W/again")" = "career_0002.old
career_0002.sav" ] || { echo "saves of the repeated sessions: $(ls "$W/again")"; fails=$((fails + 1)); }
has "$1" '^#\{"event":"session","log":1,"program":"[0-9.]+","commit":"[0-9a-f]+(-dirty)?"'
has "$1" '"Player.bin":"[0-9a-f]{16} '
has "$1" '^chance [0-9]+$'
has "$1" '^#\{"event":"career","club":101,"seed":[0-9]+'
has "$1" '^# a note of the player$'
has "$1" '^#\{"event":"refused","text":"there are no talks b1"\}'
has "$1" '^#\{"event":"save","slot":2,'
has "$1" '^#\{"event":"view","date":"'
has "$2" '^#\{"event":"load","slot":2,'
has "$2" '^#\{"event":"end","saved":true\}'
has "$2" '^check [0-9a-f]{16}$'
# His match: played by the stand-in when typed; the repeated log brings the report it had, and a report of another version is refused before anything changes.
has "$W/typed1.out" 'A stand-in played it, not the match engine'
has "$1" '^#\{"event":"match","date":"[-0-9]+","home":"[^"]+","away":"[^"]+","score":"[0-9]+:[0-9]+[^"]*","seed":"[0-9a-f]{16}","report":"1 [0-9]+ '
has "$W/again1.out" 'The log that is repeated gave this result'
not "$W/again1.out" 'A stand-in played it'
sed 's/"report":"1 /"report":"2 /' "$1" > "$W/version.txt"
"$HOST" --data "$DATA" --career --saves "$W/version" --script "$W/version.txt" > "$W/version.out" 2>&1
has "$W/version.out" '^Failed: a match report of version 2; this program reads version 1'
sed 's/^chance .*/chance 1/' "$1" > "$W/other.txt"
"$HOST" --data "$DATA" --career --saves "$W/other" --script "$W/other.txt" > "$W/other.out" 2>&1; [ $? = 2 ] || { echo "a changed log was not noticed"; fails=$((fails + 1)); }
# The stops of the transfer window: the days between them pass without one. The original, filmed with the same club and settings (30 December 2026), stops on
# 1, 16, 21 and 22 August. After the first match a scouting report, which comes by chance, can add a stop.
{ echo 'new 174 seed=5 seed2=6'; for i in 1 2 3 4; do printf 'next\nanswer 2\nanswer 2\nanswer 2\n'; done; echo 'quit sure=yes'; } > "$W/stops.txt"
play "$W/stops.txt" "$W/stops.out"
STOPS=$(grep -E '^2020-[0-9-]+$' "$W/stops.out" | tr '\n' ' ')
[ "$STOPS" = "2020-08-01 2020-08-16 2020-08-21 2020-08-22 " ] || { echo "other stops than the original: $STOPS"; fails=$((fails + 1)); }
[ $fails = 0 ] && echo "career program: ok"; exit $fails
