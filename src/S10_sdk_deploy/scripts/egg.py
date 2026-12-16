from pathlib import Path
from xml.etree.ElementTree import parse
from setuptools import find_packages, setup
src = Path.cwd().parents[2]/'src/drdds/package.xml'
setup(name='drdds', version=parse(src).findtext('version'),
      packages=find_packages(include=('drdds','drdds.*')))
