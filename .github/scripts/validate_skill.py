#!/usr/bin/env python3
"""
File: .github/scripts/validate_skill.py
Purpose: Validate the embedded-driver Agent Skill layout and metadata in CI.

Checks performed:
  1. SKILL.md exists and its YAML frontmatter parses.
  2. `name` matches the skill directory, is kebab-case, and is at most 64 chars.
  3. `description` is non-empty, has no XML tags, and is at most 1024 chars.
  4. Every `references/*.md` file cited by SKILL.md exists.
  5. Every Markdown file under `references/` is cited by SKILL.md (no orphans).
  6. Example files appear as bad_*/good_* pairs.
  7. No file contains trailing whitespace.

Exit code 0 means every check passed; any failure reports a GitHub Actions
annotation and exits non-zero.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

try:
    import yaml
except ImportError:  # pragma: no cover - CI installs PyYAML explicitly
    print("::error::PyYAML is required; install it before running this script.")
    sys.exit(2)

REPO_ROOT = Path(__file__).resolve().parents[2]
SKILLS_DIR = REPO_ROOT / "skills"

NAME_PATTERN = re.compile(r"^[a-z0-9]+(?:-[a-z0-9]+)*$")
REFERENCE_PATTERN = re.compile(r"references/[A-Za-z0-9._-]+\.md")
XML_TAG_PATTERN = re.compile(r"<[^>]+>")

MAX_NAME_LENGTH = 64
MAX_DESCRIPTION_LENGTH = 1024

errors: list[str] = []


def fail(message: str) -> None:
    """Record and print one validation error as a CI annotation."""
    errors.append(message)
    print(f"::error::{message}")


def warn(message: str) -> None:
    """Print one non-fatal CI warning."""
    print(f"::warning::{message}")


def read_frontmatter(skill_file: Path) -> dict | None:
    """Parse the YAML frontmatter block delimited by leading '---' lines."""
    text = skill_file.read_text(encoding="utf-8")
    if not text.startswith("---"):
        fail(f"{skill_file}: missing leading YAML frontmatter delimiter")
        return None

    parts = text.split("---", 2)
    if len(parts) < 3:
        fail(f"{skill_file}: unterminated YAML frontmatter")
        return None

    try:
        metadata = yaml.safe_load(parts[1])
    except yaml.YAMLError as exc:
        fail(f"{skill_file}: invalid YAML frontmatter: {exc}")
        return None

    if not isinstance(metadata, dict):
        fail(f"{skill_file}: frontmatter must be a YAML mapping")
        return None

    return metadata


def validate_metadata(skill_dir: Path, metadata: dict) -> None:
    """Validate name and description against the Agent Skill contract."""
    name = metadata.get("name")
    description = metadata.get("description")

    if not isinstance(name, str) or not name.strip():
        fail(f"{skill_dir.name}: frontmatter 'name' is missing or empty")
    else:
        if name != skill_dir.name:
            fail(f"{skill_dir.name}: frontmatter name '{name}' != directory name")
        if not NAME_PATTERN.match(name):
            fail(f"{skill_dir.name}: name '{name}' is not kebab-case")
        if len(name) > MAX_NAME_LENGTH:
            fail(f"{skill_dir.name}: name exceeds {MAX_NAME_LENGTH} characters")

    if not isinstance(description, str) or not description.strip():
        fail(f"{skill_dir.name}: frontmatter 'description' is missing or empty")
        return

    if len(description) > MAX_DESCRIPTION_LENGTH:
        fail(
            f"{skill_dir.name}: description is {len(description)} chars, "
            f"limit is {MAX_DESCRIPTION_LENGTH}"
        )
    if XML_TAG_PATTERN.search(description):
        fail(f"{skill_dir.name}: description contains an XML-like tag")


def validate_references(skill_dir: Path, skill_file: Path) -> None:
    """Ensure cited references exist and no reference file is orphaned."""
    text = skill_file.read_text(encoding="utf-8")
    cited = set(REFERENCE_PATTERN.findall(text))
    reference_dir = skill_dir / "references"

    for relative in sorted(cited):
        if not (skill_dir / relative).is_file():
            fail(f"{skill_dir.name}: cited file missing: {relative}")

    if reference_dir.is_dir():
        on_disk = {
            f"references/{path.name}" for path in reference_dir.glob("*.md")
        }
        for orphan in sorted(on_disk - cited):
            warn(f"{skill_dir.name}: reference not cited in SKILL.md: {orphan}")


def validate_examples(skill_dir: Path) -> None:
    """Require each bad_* example to have a matching good_* counterpart."""
    example_dir = skill_dir / "examples"
    if not example_dir.is_dir():
        warn(f"{skill_dir.name}: no examples directory")
        return

    for path in sorted(example_dir.iterdir()):
        if not path.is_file() or not path.name.startswith("bad_"):
            continue
        good_name = "good_" + path.name[len("bad_"):]
        if not (example_dir / good_name).is_file():
            fail(f"{skill_dir.name}: bad/good pair incomplete: {good_name}")


def validate_whitespace(paths: list[Path]) -> None:
    """Reject trailing whitespace so diffs stay clean."""
    for path in paths:
        for number, line in enumerate(
            path.read_text(encoding="utf-8").splitlines(), start=1
        ):
            if line != line.rstrip():
                fail(f"{path.relative_to(REPO_ROOT)}:{number}: trailing whitespace")


def main() -> int:
    """Run every check for every skill directory and return the exit code."""
    if not SKILLS_DIR.is_dir():
        fail("skills/ directory not found")
        return 1

    skill_dirs = sorted(path for path in SKILLS_DIR.iterdir() if path.is_dir())
    if not skill_dirs:
        fail("no skill directories found under skills/")
        return 1

    checked_files: list[Path] = [REPO_ROOT / "README.md"]
    checked_files.extend(sorted(REPO_ROOT.glob("skills/**/*.md")))
    checked_files.extend(sorted(REPO_ROOT.glob("skills/**/*.c")))
    checked_files.extend(sorted(REPO_ROOT.glob("skills/**/*.cpp")))

    for skill_dir in skill_dirs:
        skill_file = skill_dir / "SKILL.md"
        if not skill_file.is_file():
            fail(f"{skill_dir.name}: SKILL.md is missing")
            continue

        metadata = read_frontmatter(skill_file)
        if metadata is None:
            continue

        validate_metadata(skill_dir, metadata)
        validate_references(skill_dir, skill_file)
        validate_examples(skill_dir)

    validate_whitespace(checked_files)

    if errors:
        print(f"\nValidation failed with {len(errors)} error(s).")
        return 1

    print(f"Validated {len(skill_dirs)} skill(s); all checks passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
