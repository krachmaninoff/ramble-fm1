"""Local equivalents of the Hub workflow commands. Never tag, sign or publish."""
import argparse
import os
import subprocess
import sys

from package import release_version


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('step', choices=('check-tag', 'build', 'test'))
    parser.add_argument('tag')
    args = parser.parse_args()
    print('RAMBLE', release_version(args.tag), flush=True)

    def run(script, *options):
        subprocess.run([sys.executable, '-B', f'tools/{script}.py', *options], check=True,
                       env=dict(os.environ, RAMBLE_RELEASE_TAG=args.tag))

    if args.step == 'build':
        run('deps')
        run('device', '--release')
    elif args.step == 'test':
        subprocess.run([sys.executable, '-B', 'tests/release.py'], check=True)
        run('check', '--board', '--linked')
        run('preflight')


if __name__ == '__main__':
    main()
