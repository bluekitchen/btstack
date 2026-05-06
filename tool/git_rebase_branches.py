#!/usr/bin/env python3
import subprocess
import sys


def run_git_command(args):
    """Run a git command and return stdout as a list of lines."""
    print("$ git " + " ".join(args))
    result = subprocess.run(
        ["git"] + args,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        check=True
    )
    return result.stdout.strip().splitlines()


def get_descendant_branches(branch):
    """Return all local branches that are descendants of the given branch."""
    
    # Get the commit hash of the branch tip
    commit = run_git_command(["rev-parse", branch])[0]

    # Get all branch names that contain this commit. Use machine-readable
    # output; plain `git branch` can prefix worktree branches with '+'.
    branches = run_git_command(["branch", "--format=%(refname:short)", "--contains", commit])

    # Exclude the branch itself
    branches = [b for b in branches if b != branch]

    return branches

def switch_branch(branch):
    result = run_git_command(['switch', f'{branch}'])
    return result


def rebase_onto(old_commit, new_commit, branch):
    result = run_git_command(['rebase', '--onto', f'{new_commit}', f'{old_commit}', f'{branch}'])
    return result


def main():
    if len(sys.argv) != 3:
        print("Usage: python git_rebase_branches.py <old commit> <new commit>")
        print("\nRebases all branches based on <old commit> onto <new commit>")
        sys.exit(1)

    old_commit = sys.argv[1]
    new_commit = sys.argv[2]

    try:
        descendants = get_descendant_branches(old_commit)
    except subprocess.CalledProcessError as e:
        print(f"Error: {e.stderr.strip()}")
        sys.exit(1)

    if descendants:
        print(f"Branches based on '{old_commit}':")
        for branch in descendants:
            print(f" - Rebasing {branch} onto {new_commit}")
            try:
                result = switch_branch(branch)
                print("\n".join(result))
                result = rebase_onto(old_commit, new_commit, branch)
                print("\n".join(result))
            except subprocess.CalledProcessError as e:
                print(f"Error: {e.stderr.strip()}")
                sys.exit(1)
    else:
        print(f"No branches found based on '{old_commit}'")

if __name__ == "__main__":
    main()
