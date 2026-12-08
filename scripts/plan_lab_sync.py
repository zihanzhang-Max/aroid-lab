"""RD-03: read-only GitHub metadata snapshot, never writes to Lab."""
import argparse
import json
import re
from pathlib import Path
from urllib.request import Request, urlopen

ROOT = Path(__file__).resolve().parents[1]
MAPPING = ROOT / "integration" / "issue-map.json"

def plan(mapping, issues):
    repo = mapping["repository"]
    if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repo):
        raise ValueError("Invalid repository")
    if mapping["phase"] != "MVP-02":
        raise ValueError("Unknown phase")
    links = mapping["issues"]
    if len(set(links.values())) != len(links):
        raise ValueError("Duplicate requirement IDs")
    rows = []
    for number, requirement in sorted(links.items(), key=lambda p: int(p[0])):
        if not re.fullmatch(r"[1-9][0-9]*", number):
            raise ValueError("Invalid issue number")
        if not re.fullmatch(r"[A-Z][A-Z-]*-[0-9]+", requirement):
            raise ValueError("Invalid requirement ID")
        issue = issues[number]
        url = f"https://github.com/{repo}/issues/{number}"
        if issue.get("number") != int(number) or issue.get("html_url") != url or "pull_request" in issue:
            raise ValueError(f"Issue identity mismatch: {number}")
        if not issue["title"].startswith(f"[{requirement}]"):
            raise ValueError(f"Requirement identity mismatch: {number}")
        if issue["state"] not in ("open", "closed"):
            raise ValueError("Invalid issue state")
        rows.append({"phase": mapping["phase"], "requirement_id": requirement,
                     "github_issue": int(number), "github_url": url,
                     "github_state": issue["state"], "github_updated_at": issue["updated_at"]})
    return {"schema_version": 1, "mode": "dry-run", "repository": repo, "records": rows}

def read_public_issues(mapping):
    repo = mapping["repository"]
    if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repo):
        raise ValueError("Invalid repository")
    issues = {}
    for number in mapping["issues"]:
        if not re.fullmatch(r"[1-9][0-9]*", number):
            raise ValueError("Invalid issue number")
        req = Request(f"https://api.github.com/repos/{repo}/issues/{number}",
                      headers={"Accept": "application/vnd.github+json", "User-Agent": "aroid-lab-sync-preview"})
        with urlopen(req, timeout=20) as response:
            issues[number] = json.load(response)
    return issues

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture", type=Path, help="Use local issue JSON instead of public API")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    mapping = json.loads(MAPPING.read_text(encoding="utf-8"))
    issues = json.loads(args.fixture.read_text(encoding="utf-8")) if args.fixture else read_public_issues(mapping)
    result = plan(mapping, issues)
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

if __name__ == "__main__":
    main()
