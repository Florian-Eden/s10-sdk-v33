"""Register the nested drdds install with colcon, just like a standalone package."""
from argparse import Namespace
from pathlib import Path
import sys

from colcon_core.environment import create_environment_scripts
from colcon_core.package_descriptor import PackageDescriptor
from colcon_core.shell import get_shell_extensions
from colcon_ros.package_identification.ros import RosPackageIdentification

prefix = Path(sys.argv[1])
pkg = PackageDescriptor(prefix / 'share' / 'drdds')
ros = RosPackageIdentification()
ros.identify(pkg)
ros.augment_package(pkg)
hooks = sorted(f'share/{pkg.name}/local_setup.{ext}'
               for group in get_shell_extensions().values()
               for shell in group.values() for ext in shell.get_file_extensions())
create_environment_scripts(pkg, Namespace(install_base=prefix), additional_hooks=hooks)
