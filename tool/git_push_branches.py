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


def force_push(branch):
    result = run_git_command(['push', '--force'])
    return result


def main():
    if len(sys.argv) != 2:
        print("Usage: python git_push_branches.py <branch>")
        print("\nForce-push all branches based on <branch>, e.g. after rebase.")
        sys.exit(1)

    root_branch = sys.argv[1]

    try:
        descendants = get_descendant_branches(root_branch)
    except subprocess.CalledProcessError as e:
        print(f"Error: {e.stderr.strip()}")
        sys.exit(1)

    try:
        print(f"Force push '{root_branch}':")
        result = switch_branch(root_branch)
        print("\n".join(result))
        result = force_push(root_branch)
        print("\n".join(result))
    except subprocess.CalledProcessError as e:
        print(f"Error: {e.stderr.strip()}")
        sys.exit(1)

    if descendants:
        print(f"Branches based on '{root_branch}':")
        for branch in descendants:
            if branch in ['master', 'develop']:
                continue
            print(f" - Force push {branch}")
            try:
                result = switch_branch(branch)
                print("\n".join(result))
                result = force_push(branch)
                print("\n".join(result))
            except subprocess.CalledProcessError as e:
                print(f"Error: {e.stderr.strip()}")
                sys.exit(1)
    else:
        print(f"No branches found based on '{root_branch}'")

if __name__ == "__main__":
    main()
