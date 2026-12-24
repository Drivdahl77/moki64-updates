"""Run before/after timing without the full acceptance workload."""
from pathlib import Path
source=(Path(__file__).with_name('correction_acceptance.py')).read_text()
exec(compile(source[:source.index("p=image('acceptance')")],__file__,'exec'))
