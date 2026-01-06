#!/usr/bin/env python3
"""
PlatformIO pre-build script to embed web files.
Automatically regenerates web_content.h if source files changed.
"""

import os
import sys
from pathlib import Path

Import("env")

# Paths
project_dir = Path(env.get("PROJECT_DIR"))
data_dir = project_dir / "data"
output_file = project_dir / "src" / "web_content.h"
script_file = project_dir / "scripts" / "embed_webfiles.py"

def should_regenerate():
    """Check if web_content.h needs regeneration."""
    if not output_file.exists():
        return True
    
    output_mtime = output_file.stat().st_mtime
    
    # Check if any source file is newer
    for root, dirs, files in os.walk(data_dir):
        for f in files:
            filepath = Path(root) / f
            if filepath.stat().st_mtime > output_mtime:
                return True
    
    # Check if embed script is newer
    if script_file.stat().st_mtime > output_mtime:
        return True
    
    return False

def run_embed_script(source, target, env):
    """Run the embed_webfiles.py script."""
    if should_regenerate():
        print("Regenerating web_content.h...")
        import subprocess
        result = subprocess.run(
            [sys.executable, str(script_file)],
            cwd=str(project_dir),
            capture_output=True,
            text=True
        )
        if result.returncode != 0:
            print(f"Error: {result.stderr}")
            env.Exit(1)
        print(result.stdout)
    else:
        print("web_content.h is up to date")

# Register the pre-build action
env.AddPreAction("buildprog", run_embed_script)
