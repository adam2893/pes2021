"""Where the research tools find things. No path of a computer is written down: private-reference/, the game and the current name database
exist in the main checkout only, and that is found from this file's place, from a worktree too.
PES_MAIN, PES_PRIVATE and PES_EXE override. A tool: sys.path.insert(0, <src/tools>); from paths import MAIN, PRIVATE"""
import os

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))  # the checkout this file is in


def main_checkout(repo):
    link = os.path.join(repo, '.git')
    if os.path.isfile(link):  # a worktree: "gitdir: <main>/.git/worktrees/<name>"
        gitdir = open(link).read().split(':', 1)[1].strip()
        if os.sep + os.path.join('.git', 'worktrees') + os.sep in gitdir: return gitdir.split(os.sep + '.git' + os.sep)[0]
    return repo


MAIN = os.environ.get('PES_MAIN') or main_checkout(REPO)
PRIVATE = os.environ.get('PES_PRIVATE') or os.path.join(MAIN, 'private-reference')
EXE = os.environ.get('PES_EXE') or os.path.join(MAIN, 'eFootball-PES-2021', 'eFootball PES 2021', 'PES2021.exe')
