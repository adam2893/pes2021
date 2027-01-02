#!/bin/sh
# Records the calls that tests/game/match_port_test.cpp repeats for slices B and C, one file for each rule. A rule needs it again when the layout of its call has changed.
# A file is only written when the port gives what the original gave in every call; what is missing at the end is listed. All of them take most of a day, one after the other: the live ones (kick_action, dribble_live, trap_live) 10 to 20 minutes each.
# usage: store_rows.sh <library> <exe> <image> <ucrtbase.img> <folder of states> <folder to write> [<name>...]
# PYTHON: the interpreter with unicorn (default python3)
set -f   # no file names for a *
library=$1 exe=$2 image=$3 crt=$4 states=$5 out=$6; shift 6; wanted=" $* "
tools=$(cd "$(dirname "$0")" && pwd); mkdir -p "$out"; missing=
case $library:$out in /*:/*) ;; *) echo "the library and the folders have to be absolute paths"; exit 2;; esac
cd "$tools/../../.."   # some of the checks read the port's own tables
asked() { [ "$wanted" = "  " ] || case "$wanted" in *" $name "*) ;; *) return 1;; esac; }
run() {   # <name> <tool> <what comes before the library> -- <what comes after the image files>; OUT stands for the file to write
  name=$1 tool=$2; shift 2; asked || return 0
  before=; while [ "$1" != -- ]; do before="$before $1"; shift; done; shift
  file=$out/$name.bin; after=$(echo "$*" | sed "s|OUT|$file|"); rm -f "$file"
  nice "${PYTHON:-python3}" "$tools/$tool.py" $before "$library" "$exe" "${from:-$image}" "$crt" $after < /dev/null > "$out/$name.txt" 2>&1
  if [ -f "$file" ]; then rm "$out/$name.txt"; echo "$name $(du -h "$file" | cut -f1)"; else missing="$missing $name"; echo "$name: nothing written, see $out/$name.txt"; fi
}
at() { from=$image+$states/$1.gz; }

# the ball and the player on it, first written with slices A and B
for seed in 1 2; do run step_$seed port_check made-up -- choose_kick,play_kick 90:$seed OUT 900; done
from=$image+$states/../lab/sp1_02/me_sp1_02_k99.dmp; [ -f "${from#*+}" ] && from=${from#*+} && run real_k99 port_check watch -- set_up_restart,choose_kick,play_kick 45 OUT 3; from=
for seed in 51 52; do run move_$seed move_check -- 700 $seed - -1 store=OUT; done
run move_live_1 move_live -- 5 47:90:127*25,47:200:127*25,4a:320:127*15 store=OUT
run dribble_31 dribble_check -- 5 81:90:127*1 500 31 - - store=OUT
run dribble_32 dribble_check -- 5 81:90:127*1 500 32 - - store=OUT
run dribble_41 dribble_check -- 5 81:90:127*30 1500 41 - - store=OUT
run dribble_live_a dribble_live -- 5 46:180:127*50,46:270:127*50,47:270:127*70,47:200:127*50,4a:160:80*50 store=OUT
run dribble_live_b dribble_live -- 5 47:180:127*80,47:90:127*50,46:0:127*50,46:45:60*50,none:0:0*40 store=OUT
run dribble_live_c dribble_live -- 5 46:225:70*50,46:135:127*40,47:315:127*60,46:120:127*50,4a:60:127*40,47:60:127*30 store=OUT
for seed in 1 2 5 7; do run kick_action_$seed kick_live -- 5 none*3 then=$seed:9 store=OUT; done
run commands command_check pads -- 60 4 OUT
run kick_buttons_1 command_check kicks -- 5 40 4 OUT
run kick_buttons_2 command_check kicks -- 5 40 11 OUT
run kick_orders_1 command_check aims -- 5 1500 1 OUT
run kick_situation_1 kick_check -- 5 200 1 - store=OUT
run kick_choice_1 kick_choice_check -- 5 60 1 workers=1 store=OUT
run kick_fit_1 kick_fit_check -- 5 60 1 workers=1 store=OUT
run skill_orders_1 command_check skills -- 5 1500 1 OUT
run skill_choice_1 skill_check -- 5 800 choice 1 workers=1 store=OUT
run skill_play_1 skill_play_check -- 5 700 all 4 workers=1 store=OUT
for rule in "choose trap 800 2" "fast fast 300 2" "fit fit 150 2" "further further 400 2" "search search 300 3" "touch touch 400 2"; do
  set -- $rule; run trap_$1_1 trap_check -- 5 $3 $2 $4 workers=1 store=OUT
done
from=$image+$states/../lab/states/s5_pass30_f100.gz; run trap_live_a trap_live -- 6 P-:0:0*3 then=4:8 store=OUT
from=$image+$states/../lab/states/s5_pass120_f60.gz; run trap_live_b trap_live -- 7 P-:0:0*3 then=3:8 store=OUT
run trap_orders_1 command_check traps -- 7 600 1 OUT
from=

# slice C: bodies that meet, and who has the ball
at s5_c106; run contact_pushes contact_check pushes -- 600 41 OUT; from=   # needs a frame in which somebody moves by himself
for rule in shares set_back record judge reach stagger recovery upset balance ball possession; do run contact_$rule contact_check $rule -- 600 41 OUT; done
for rule in choice pressed touch slide slide_touch aim; do run tackle_$rule tackle_check $rule -- 600 41 OUT; done
for rule in start may lets move begin run away hands; do run duel_$rule duel_check $rule -- 600 41 store=OUT; done
for rule in self_tackle surprise reaction_time dodge_aside next_play ball_plans reach_time possession_side ball_meeting way_plan clearance_way ease_off hands_law running_form; do run $rule ${rule}_check -- 500 41 OUT; done
for rule in arm block dodge; do run $rule ${rule}_check -- 600 41 store=OUT; done
for rule in break air; do run kick_$rule kick_break_check $rule -- 600 41 store=OUT; done
at trap_90; run press press_check -- 13 600 41 store=OUT
at cf_40; for rule in search frame begin leave touch; do run table_$rule table_dribble_check -- 5 40 $rule 120 41 - store=OUT; done
from=

# slice C: the goalkeeper
run keeper_move keeper_move_check -- 400 41 -1 store=OUT
for rule in clips step flags rules search trial start hands crouch kick touch letgo; do run save_$rule save_check $rule -- 300 41 OUT; done
for rule in aims scoops again after pulls; do run save_change_$rule save_change_check $rule -- 400 41 store=OUT; done
for rule in challenged run_over loose_ball; do run save_rise_$rule save_rise_check $rule -- 400 41 store=OUT; done
for rule in aim stand strike; do run penalty_$rule penalty_kick_check $rule -- 300 41 store=OUT; done
run save_lift save_lift_check -- 400 41 store=OUT
at thr100; run keeper_hands command_check hands -- 11 40 41 OUT; from=   # a goalkeeper who has just caught the ball
for rule in save_block save_clear save_decision save_judge save_late_block save_later save_request save_ways penalty_dive ball_pick_up; do run $rule ${rule}_check -- 300 41 OUT; done
for rule in after_catch claim mind out penalty place press ready run sends work; do run keeper_$rule keeper_${rule}_check -- 300 41 OUT; done
# slice D: the teams
at cf_40; run marking marking_live -- 2 print=0 questions=1 made_up=30 seed=3 store=OUT stored=60
run mark_place mark_place_live -- 2 print=0 made_up=30 seed=3 store=OUT stored=60
run first_defender first_defender_live -- 2 print=0 made_up=30 seed=3 store=OUT stored=60
run numbers_at_back numbers_at_back_live -- 3 print=0 made_up=30 seed=3 store=OUT stored=60; from=
[ -z "$missing" ] || { echo "missing:$missing"; exit 1; }
