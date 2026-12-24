"""Exercise the release HTML with a disposable Chromium profile."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

root = Path(__file__).resolve().parents[1]
html = (root / "build-release/PressScribe.html").read_text()
assert "data:image/png;base64," in html
checks = """
<script>
function send(type,key){window.dispatchEvent(new KeyboardEvent(type,{key}))}
for(const pair of ['jl','lj']){
 reset();
 for(const k of pair)send('keydown',k);
 for(const k of pair)send('keyup',k);
 if(pad.value!=='Hello beautiful ') throw Error('chord mismatch');
}
get('reset').click();get('combo').click();
if(pad.value!=='Hello beautiful ')throw Error('shortcut mismatch');
get('mic').click();
if(!pad.value.endsWith('sample phrase'))throw Error('mic mismatch');
get('enter').click();
if(!pad.value.endsWith('\\n'))throw Error('enter mismatch');
document.title='Checks passed';
</script>"""
with TemporaryDirectory() as tmp:
    p = Path(tmp)/'test.html'
    p.write_text(html.replace('</html>', checks+'</html>'))
    result = subprocess.run(['chromium','--headless','--no-first-run',
                             '--disable-background-networking', '--disable-gpu',
                             '--user-data-dir='+tmp+'/profile','--dump-dom',p.as_uri()],
                            stdout=subprocess.PIPE, check=True, timeout=30)
    assert b'<title>Checks passed</title>' in result.stdout
print("Browser checks passed")
