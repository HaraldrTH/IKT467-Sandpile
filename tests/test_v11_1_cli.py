import pathlib
import subprocess
import sys
import tempfile

exe = sys.argv[1]
with tempfile.TemporaryDirectory(prefix="sandpile_v111_") as tmp:
    output = pathlib.Path(tmp) / "results"
    result = subprocess.run([
        exe, "--geometries", "cubic26", "--sizes", "12", "--threshold-mode", "relative",
        "--thresholds", "1", "--trials", "1", "--additions", "2", "--seed", "42",
        "--initial-excess-min", "1", "--initial-excess-max", "2",
        "--output", str(output), "--progress-ms", "1", "--save-every", "1000"
    ], capture_output=True, text=True, timeout=30)
    assert result.returncode == 0, (result.returncode,result.stdout,result.stderr)
    phases = [line for line in result.stderr.splitlines() if line.startswith("SP_PHASE ")]
    assert any("phase=stabilizing" in line for line in phases), result.stderr
    assert any("phase=stabilized" in line for line in phases), result.stderr
    assert "rounds=" in phases[-1] and "elapsed_ms=" in phases[-1], phases[-1]
    assert "completed_additions=2" in result.stdout
    print("v11.1 CLI stabilization heartbeat protocol passed")
