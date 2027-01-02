#!/usr/bin/env python3
"""Each part of a career's state (the members of ml::World) has an owner: only the files named here write it. Prints every other writer; exit 1 when there is
one, or when a member has no row. A test (`career_owners`).

Free to write everything: what fills a World from outside (src/platform/pc: captured memory, the creation from game files), the save, and the research tools.
A row with several files says why. The text of the source is searched for writes through a World named w, w_, c.w or ctx.w; a write through a reference taken
before is not seen."""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / "src/game"
FREE = ("ml/world_save.cpp",)
OWNERS = {
    "teams": "ml/national_squads.cpp ml/player_moves.cpp ml/stored_team.cpp",  # stored_team: a club taken into a match outside a career; players between teams; a national squad is loans of players
    "players": "ml/competition_day.cpp ml/day_players.cpp ml/manager_posts.cpp ml/ml_day.cpp ml/national_squads.cpp ml/player_moves.cpp ml/season_switch.cpp ml/shirt_numbers.cpp ml/stored_team.cpp ml/user_commands.cpp ml/winter_switch.cpp",  # national_squads: the number in the national team; player_moves: club, contract, loan; ml_day: condition, morale; shirt_numbers: the number, matches; season_switch and winter_switch: age, new players; the manager's orders; his posts; competition_day: how tired they are, in the modes League and Cup
    "club_team_lineup": "",
    "cpu_club_budgets": "",
    "manager_club": "ml/competition_day.cpp ml/competition_mode.cpp ml/manager_posts.cpp",  # League and Cup: the one of several people who plays next; the people chosen before it begins
    "club_job": "ml/manager_posts.cpp",
    "national_job": "ml/manager_posts.cpp",
    "dev": "ml/ml_day.cpp ml/player_moves.cpp ml/season_switch.cpp ml/user_training.cpp ml/winter_switch.cpp ml/stored_team.cpp",  # growth and age: the day, the two switches, the manager's training; a move resets a player's values of the year
    "matches": "ml/competition_rules.cpp ml/day_competitions.cpp ml/scene_tests.cpp ml/season_refile.cpp",  # the competitions, which file matches and take old ones away; results in ml_day.cpp (through a reference)
    "calendar": "ml/calendar.cpp ml/calendar_fill.cpp",  # calendar.cpp the slots, calendar_fill.cpp the season's fill
    "own_fake_slots": "ml/calendar_fill.cpp",
    "day_matches": "",
    "reg2_teams": "ml/regulation_setup.cpp ml/season_creation.cpp",  # the competitions as a career begins
    "regs": "ml/regulation_setup.cpp",
    "reg_words": "ml/regulation_setup.cpp",
    "venue": "",
    "nation_ranking": "",
    "club_ranking": "ml/club_rank_day.cpp",
    "club_rank_points": "ml/club_rank_day.cpp",
    "last_results": "",
    "awards": "ml/awards.cpp",
    "monthly_eleven": "ml/awards.cpp",
    "players_of_year": "",
    "coaches": "",
    "recent_coaches": "ml/coaches.cpp",
    "coach_moves": "ml/coaches.cpp",
    "coach_of_year": "ml/coaches.cpp",
    "squad_meter": "ml/manager_posts.cpp ml/season_switch.cpp ml/squad_meter.cpp ml/user_commands.cpp ml/user_training.cpp",  # the squad's mood by its own rules (squad_meter.cpp); a new club, the season's switch, a signing and a departure add or remove players
    "reg_teams": "ml/competition_mode.cpp ml/competition_rules.cpp ml/day_competitions.cpp ml/regulation_setup.cpp ml/season_build.cpp ml/season_creation.cpp ml/season_refile.cpp",  # the competitions: who is entered, at creation and at each build of the season; the places of a KONAMI League and Cup
    "league_keys": "ml/regulation_setup.cpp ml/season_creation.cpp",  # the competitions as a career begins
    "finance": "ml/general_settings.cpp ml/ml_day.cpp ml/user_finance.cpp",  # user_finance.cpp; the manager's setting of the budgets; the month's settlement is a step of ml_day.cpp
    "training": "ml/career_growth.cpp ml/manager_posts.cpp ml/rating_course.cpp ml/user_training.cpp",  # user_training.cpp; the ratings of the half years: rating_course.cpp; a new club empties it, a World from a capture gets its table in career_growth.cpp
    "training_hold_key": "",
    "talks_news": "ml/mailbox.cpp ml/negotiation_news.cpp",  # the same for negotiations
    "training_news": "ml/mailbox.cpp ml/user_training.cpp",  # the training writes it, the mails of the next stop empty it
    "news": "ml/news.cpp",
    "news_told": "ml/news.cpp",
    "news_moves": "ml/news.cpp",
    "mailbox": "ml/mailbox.cpp",  # whoever shows the box marks a mail as read
    "history": "ml/manager_history.cpp",
    "signing_explained": "ml/mailbox.cpp",
    "explained": "ml/explained.cpp",
    "stored_plans": "ml/game_plan.cpp",
    "simple_plan": "ml/game_plan.cpp",
    "preferences": "ml/general_settings.cpp",
    "auto_save": "ml/general_settings.cpp",
    "match_weather": "ml/day_players.cpp",  # where his match of the day is prepared
    "mode": "ml/competition_mode.cpp",  # the people, until it has begun
    "own_ground": "ml/match_weather.cpp",
    "season_managers": "ml/awards.cpp",
    "transfer_news": "ml/transfer_news.cpp",
    "messages": "ml/ml_day.cpp",
    "treble_noted": "ml/messages.cpp ml/ml_day.cpp",  # messages.cpp; the day step forgets it when a post was taken
    "scenes": "ml/scenes.cpp",
    "scenes_day": "ml/scenes.cpp",
    "scene_wait": "ml/scene_automation.cpp ml/scenes.cpp",  # scenes.cpp, and the automatic answers for careers without a person
    "title_races": "ml/title_race.cpp",
    "group_races": "ml/title_race.cpp",
    "followers": "ml/scenes.cpp",
    "job": "ml/manager_posts.cpp",
    "manager_offers": "ml/manager_offers.cpp",
    "last_scene": "ml/scenes.cpp",
    "squad_use": "ml/played_match.cpp",
    "objectives": "",
    "objective_latch": "ml/objectives_cycle.cpp",
    "scene_active": "ml/ml_day.cpp",
    "streaks": "ml/manager_posts.cpp ml/objectives_cycle.cpp",  # objectives_cycle.cpp; a new club starts again
    "entry_keys": "",
    "next_entrants": "ml/day_competitions.cpp ml/season_build.cpp",  # the competitions: places for the next season
    "club_rank_byte": "ml/club_rank_day.cpp",
    "user_club_old_rank": "ml/club_rank_day.cpp",
    "renew_thr": "ml/renewal.cpp",
    "renew_thr_set": "ml/renewal.cpp",
    "date": "ml/ml_day.cpp ml/world_calendar.cpp",  # world_calendar.cpp (set_date); the day step moves the date before it moves the day
    "duty_from": "ml/competition_day.cpp ml/deadline_day.cpp ml/ml_day.cpp",  # the day step, and the last hours of the window; the day of the modes League and Cup
    "august_start": "ml/competition_day.cpp ml/ml_day.cpp",  # the day of a career, and of the mode League
    "season_month": "ml/calendar_fill.cpp ml/manager_posts.cpp",  # calendar_fill.cpp at creation; a new club has the season of its league
    "year": "ml/world_calendar.cpp",
    "day": "ml/world_calendar.cpp",
    "agents": "ml/agent_queue.cpp ml/general_settings.cpp ml/manager_posts.cpp ml/ml_day.cpp scout/club_pass.cpp scout/club_plan.cpp",  # agent_queue.cpp the queue, club_pass.cpp and club_plan.cpp the search; a new club and a loaded career build it again
    "scout": "ml/manager_posts.cpp scout/scout_day.cpp",  # scout_day.cpp; a new club starts without one
    "contract_gate": "",
    "season_start": "",
    "user_wake_date": "ml/user_commands.cpp scout/scout_day.cpp",  # the manager's order, and a scout's find
    "deals": "ml/deadline_day.cpp ml/ml_day.cpp ml/negotiation_news.cpp ml/user_incoming.cpp ml/messages.cpp ml/user_answer.cpp ml/user_commands.cpp ml/user_offer.cpp ml/user_renewal.cpp",  # one file per kind of deal; messages.cpp marks what the manager was told
    "deadline_hours": "ml/deadline_day.cpp",
    "deadline_started": "ml/deadline_day.cpp",
    "renewal_setting": "ml/general_settings.cpp",
    "transfer_stops": "ml/general_settings.cpp",
    "player_events": "",
}
WORLD = r"\b(?:w|w_|c\.w|ctx\.w|world)"
CHANGES = r"(?:push_back|insert|emplace|emplace_back|erase|clear|assign|resize|pop_back|swap|fill|reset|merge)"
PATH = r"(?:(?:\.|->)\w+|\[[^\]]*\]|\.at\([^)]*\))*"


def members():
    text = (GAME / "ml/ml_day.h").read_text(encoding="utf-8")
    body = text[text.index("struct World {"):]
    names, depth = [], 0
    for line in body[:body.index("\n};")].split("\n")[1:]:
        code = re.sub(r"//.*", "", line)
        m = re.match(r"\s+[\w:<>,\s\*&]+?[\s>](\w+)(\{[^}]*\}| = [^;]*)?;", code) if depth == 0 and "(" not in code else None
        if m:
            names.append(m[1])
        depth += code.count("{") - code.count("}")
        m = re.match(r"\s+\} (\w+)", code) if depth == 0 else None
        if m:
            names.append(m[1])
    return names


def writes(text, member):
    a = rf"{WORLD}\.{member}\b{PATH}"
    return re.search(rf"{a}\s*(?:=(?!=)|\+=|-=|\|=|&=|\+\+|--)|{a}\.{CHANGES}\(|(?:\+\+|--){a}", text) is not None


def main():
    assert writes("w.date = 1;", "date") and writes("c.w.deals.push_back(d);", "deals") and not writes("if (w.date == 1)", "date")
    names = members()
    bad = [f"no owner named: {m}" for m in names if m not in OWNERS] + [f"no such part: {m}" for m in OWNERS if m not in names]
    for f in sorted(GAME.rglob("*.cpp")):
        rel = str(f.relative_to(GAME))
        if rel in FREE:
            continue
        text = re.sub(r"//[^\n]*", "", f.read_text(encoding="utf-8"))
        bad += [f"{rel} writes {m}, which belongs to {OWNERS[m] or 'nobody'}" for m in names if m in OWNERS and rel not in OWNERS[m].split() and writes(text, m)]
    for b in bad:
        print(b)
    print(f"check_owners: {len(names)} parts, {len(bad)} faults")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
