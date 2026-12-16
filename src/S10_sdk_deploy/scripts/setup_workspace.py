"""Build the merged workspace environment using colcon's installed extensions."""
from argparse import Namespace
from pathlib import Path
from colcon_core.environment import create_environment_scripts, get_environment_extensions
from colcon_core.prefix_path import get_prefix_path_extensions
from colcon_core.package_descriptor import PackageDescriptor
from colcon_core.shell import get_shell_extensions
from colcon_core.verb import check_and_mark_install_layout
from colcon_ros.package_identification.ros import RosPackageIdentification

# Resolve plugins and load package parsers while Ninja builds both packages.
import catkin_pkg.package
import catkin_pkg.condition
get_environment_extensions()
get_prefix_path_extensions()
shells = [shell for group in get_shell_extensions().values() for shell in group.values()]


def describe(source):
    pkg = PackageDescriptor(Path('src') / source)
    ros = RosPackageIdentification()
    ros.identify(pkg)
    ros.augment_package(pkg)
    return pkg


# Read the same package.xml files CMake will install. Only the probes for
# actual library and include directories must wait for installation.
packages = [describe(name) for name in ('drdds', 'S10_sdk_deploy')]


def create_prefix():
    prefix = Path('install').resolve()
    prefix.mkdir(exist_ok=True)
    check_and_mark_install_layout(prefix, merge_install=True)
    (prefix / 'COLCON_IGNORE').touch()
    Path('build/COLCON_IGNORE').touch()
    for shell in shells:
        shell.create_prefix_script(prefix, True)


def create_hooks():
    prefix = Path('install').resolve()
    for pkg in packages:
        hooks = sorted(f'share/{pkg.name}/local_setup.{ext}'
                       for shell in shells for ext in shell.get_file_extensions())
        create_environment_scripts(pkg, Namespace(install_base=prefix), additional_hooks=hooks)


if __name__ == '__main__':
    import sys
    # On a rebuild an earlier stamp can exist. Only fresh builds can
    # prepare the prefix before the parent confirms installation.
    if sys.argv[1:] not in ([], ['--fresh'], ['--update']):
        raise SystemExit('Unexpected environment setup option')
    if sys.argv[1:] == ['--fresh']:
        create_prefix()
    if sys.argv[1:] == ['--fresh']:
        # This helper is short lived. Collect import-time cycles while the
        # compiler is busy. Keep the initialized plugins in the permanent
        # generation. Normal finalizers and hook writes still run on exit.
        import gc
        gc.collect()
        gc.freeze()
    if sys.argv[1:] and sys.stdin.buffer.read(1) != b'1':
        raise SystemExit('Build ended before the package install completed')
    if sys.argv[1:] != ['--fresh']:
        create_prefix()
    create_hooks()
