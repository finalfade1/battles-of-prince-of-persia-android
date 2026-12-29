"""Create a separate manifest for CPU profiling. Preserve the release source."""
from pathlib import Path
from xml.etree import ElementTree as ET
import sys

def profile(source, output):
    if source.resolve()==output.resolve() or output.is_symlink():
        raise ValueError("Require a separate output manifest")
    raw=source.read_bytes()
    root=ET.fromstring(raw)
    app=root.find('application')
    android='{http://schemas.android.com/apk/res/android}'
    if app is None or app.get(android+'debuggable','false')!='false' or app.find('profileable') is not None:
        raise ValueError('Expected a release manifest without profiling')
    marker=b'</application>'
    if raw.count(marker)!=1:raise ValueError('Unexpected application markup')
    updated=raw.replace(marker,b'<profileable android:shell="true" />\\n    </application>'.replace(b'\\n',b'\n'))
    after=ET.fromstring(updated)
    item=after.find('application/profileable')
    if item is None or item.get(android+'shell')!='true':raise ValueError('Missing opt-in')
    output.parent.mkdir(parents=True,exist_ok=True)
    output.write_bytes(updated)
if __name__=='__main__':profile(Path(sys.argv[1]),Path(sys.argv[2]))
