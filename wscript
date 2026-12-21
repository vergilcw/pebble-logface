#
# This file is the default set of rules to compile a Pebble application.
#
# Feel free to customize this to your needs.
#
import os.path

top = '.'
out = 'build'


def options(ctx):
    ctx.load('pebble_sdk')


def configure(ctx):
    """
    This method is used to configure your build. ctx.load(`pebble_sdk`) automatically configures
    a build for each valid platform in `targetPlatforms`. Platform-specific configuration: add your
    change after calling ctx.load('pebble_sdk') and make sure to set the correct environment first.
    Universal configuration: add your change prior to calling ctx.load('pebble_sdk').
    """
    ctx.load('pebble_sdk')


def build(ctx):
    ctx.load('pebble_sdk')

    build_worker = os.path.exists('worker_src')
    binaries = []

    cached_env = ctx.env
    for platform in ctx.env.TARGET_PLATFORMS:
        ctx.env = ctx.all_envs[platform]
        ctx.set_group(ctx.env.PLATFORM_NAME)
        # Development switch for previewing candidate numeral fonts: LF_FONT=<index> pebble build
        ctx.env.append_unique('DEFINES', 'LF_FONT={}'.format(int(os.environ.get('LF_FONT', '0'))))
        # Hands and signals until the settings page exists: LF_HANDS (shape), LF_HOUR_FILL, LF_MINUTE_FILL,
        # LF_HAND_WIDTH, LF_OUTLINE, LF_HALO, LF_SECONDS, LF_WINDOW_FROM, LF_WINDOW_TO (see src/c/main.c).
        for key in ('LF_HANDS', 'LF_HOUR_FILL', 'LF_MINUTE_FILL', 'LF_HAND_WIDTH', 'LF_OUTLINE', 'LF_HALO',
                    'LF_SECONDS', 'LF_WINDOW_FROM', 'LF_WINDOW_TO', 'LF_VIBE_DISCONNECT', 'LF_VIBE_HOURLY',
                    'LF_VIBE_FROM', 'LF_VIBE_TO', 'LF_QUIET_ICON', 'LF_SHOW_QUIET'):
            if os.environ.get(key):
                ctx.env.append_unique('DEFINES', '{}={}'.format(key, int(os.environ[key])))
        # LF_SHOW_DISCONNECTED=1 pebble build: preview the center pin as if the phone were disconnected.
        if os.environ.get('LF_SHOW_DISCONNECTED'):
            ctx.env.append_unique('DEFINES', 'LF_SHOW_DISCONNECTED=1')
        # LF_ROUND_SIZE=<0..2> pebble build: Pebble Round 2 numerals at 21, 24 or 27 px.
        ctx.env.append_unique('DEFINES', 'LF_ROUND_SIZE={}'.format(int(os.environ.get('LF_ROUND_SIZE', '0'))))
        # LF_DEBUG_INK=1 pebble build: frame each numeral's computed ink box in red.
        if os.environ.get('LF_DEBUG_INK'):
            ctx.env.append_unique('DEFINES', 'LF_DEBUG_INK=1')
        app_elf = '{}/pebble-app.elf'.format(ctx.env.BUILD_DIR)
        ctx.pbl_build(source=ctx.path.ant_glob('src/c/**/*.c'), target=app_elf, bin_type='app')

        if build_worker:
            worker_elf = '{}/pebble-worker.elf'.format(ctx.env.BUILD_DIR)
            binaries.append({'platform': platform, 'app_elf': app_elf, 'worker_elf': worker_elf})
            ctx.pbl_build(source=ctx.path.ant_glob('worker_src/c/**/*.c'),
                          target=worker_elf,
                          bin_type='worker')
        else:
            binaries.append({'platform': platform, 'app_elf': app_elf})
    ctx.env = cached_env

    ctx.set_group('bundle')
    ctx.pbl_bundle(binaries=binaries,
                   js=ctx.path.ant_glob(['src/pkjs/**/*.js',
                                         'src/pkjs/**/*.json',
                                         'src/common/**/*.js']),
                   js_entry_file='src/pkjs/index.js')
