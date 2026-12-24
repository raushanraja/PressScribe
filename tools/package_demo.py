"""Bundle the enclosure render so the release works from a single offline file."""
import base64
from pathlib import Path

root = Path(__file__).resolve().parents[1]
page = (root / "software/demo/index.html").read_text()
image = base64.b64encode((root / "docs/images/side_buttons.png").read_bytes()).decode()
out = root / "build-release"
out.mkdir(exist_ok=True)
(out / "PressScribe.html").write_text(page.replace("../../docs/images/side_buttons.png",
                                                   "data:image/png;base64," + image))
