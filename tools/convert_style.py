#!/usr/bin/env python3
"""
Convert src/ C files:
  1. Allman braces  -> K&R braces
  2. PascalCase function names -> snake_case
"""

import re
import sys

# ---------------------------------------------------------------------------
# Rename table — the old PascalCase names; the snake_case name is derived by
# to_snake() unless OVERRIDES gives one. Sorted longest-first so longer names
# are replaced before any shorter name that is a prefix of them.
# ---------------------------------------------------------------------------
_OLD_NAMES = [
    # EVENT globals (function-pointer variables)
    'Action', 'Responder', 'Ticker', 'Drawer',
    'Cheat_Responder', 'Rope_Ticker', 'Rope_Drawer',
    'Miner_Ticker', 'Miner_Drawer',

    # Struct members (EVENT)
    'DoMove', 'DoDraw', 'DoSfx', 'DoPlay',

    # Audio
    'Audio_Init', 'Audio_Music', 'Audio_Output', 'Audio_Play',
    'Audio_ReduceMusicSpeed', 'Audio_Sfx', 'Audio_WillySfx',

    # Cheat / Codes / Die / Gameover / Loader / Title
    'Cheat_Disabled', 'Cheat_Enabled', 'Codes_Action',
    'Die_Action', 'Die_Drawer', 'Die_Init', 'Die_Ticker',
    'Gameover_Action', 'Gameover_Drawer', 'Gameover_Init', 'Gameover_Ticker',
    'Loader_Action', 'Title_Action',

    # Game
    'Game_Action', 'Game_ChangeLevel', 'Game_CheatEnabled', 'Game_DrawStatus',
    'Game_GameReset', 'Game_GotItem', 'Game_InitRoom', 'Game_Pause',

    # Level
    'Level_Dir', 'Level_Drawer', 'Level_EraseItem', 'Level_GetTileRamp',
    'Level_GetTileType', 'Level_Init', 'Level_ItemCount', 'Level_RestoreItems',
    'Level_SetBorder', 'Level_Ticker',

    # Miner
    'Miner_DrawSeqSprite', 'Miner_IncSeq', 'Miner_Init', 'Miner_Restore',
    'Miner_Save', 'Miner_SetSeq',

    # Robots / Rope
    'Robots_DrawCheat', 'Robots_Drawer', 'Robots_Flush', 'Robots_Init',
    'Robots_Ticker', 'Rope_Init',

    # System / Timer
    'System_Border', 'System_GetEvent', 'System_IsJoyFire', 'System_IsJoyLeft',
    'System_IsJoyRight', 'System_IsKey', 'System_Rnd', 'System_SetPixel',
    'Timer_Set', 'Timer_Update',

    # Video
    'Video_CycleColours', 'Video_DrawArrow', 'Video_DrawMiner', 'Video_DrawRobot',
    'Video_DrawRopeSeg', 'Video_DrawSprite', 'Video_DrawTile', 'Video_GetPixel',
    'Video_PixelFill', 'Video_PixelInkFill', 'Video_PixelPaperFill',
    'Video_SetPixel', 'Video_TextWidth', 'Video_Viewport', 'Video_Write',
    'Video_WriteLarge',

    # Internal Do* — state-machine / event functions
    'DoChannelOff', 'DoClockUpdate', 'DoCodesDrawer', 'DoCodesResponder',
    'DoCodesTicker', 'DoDrawArrow', 'DoDrawClock', 'DoDrawOnce', 'DoDrawRobot',
    'DoDrawToilet', 'DoFlash', 'DoGameDrawer', 'DoGameResponder', 'DoGameTicker',
    'DoItem', 'DoLoaderDrawer1', 'DoLoaderDrawer2', 'DoLoaderDrawer3',
    'DoLoaderResponder', 'DoLoaderTicker', 'DoMinerTicker', 'DoMoveArrowLeft',
    'DoMoveArrowRight', 'DoMoveDown', 'DoMoveLeft', 'DoMoveMaria', 'DoMoveRight',
    'DoMoveStatic', 'DoMoveUp', 'DoNothing', 'DoPauseDrawer', 'DoPauseTicker',
    'DoPhase', 'DoQuit', 'DoRopeDrawer', 'DoRopeTicker', 'DoSfxOff', 'DoSfxOn',
    'DoSfxPlay', 'DoSfxWilly', 'DoTile', 'DoTitleDrawer', 'DoTitleInit',
    'DoTitleResponder', 'DoTitleTicker',

    # Internal helpers
    'ChannelPan', 'ChannelStereo', 'ClockTicker', 'DrawCursor', 'DrawItems',
    'GameDrawLives', 'GameStart', 'GetCode', 'IsSolid', 'MoveLeftRight',
    'MusicReset', 'SdlCallback', 'TextCode', 'UpdateDir',
]

# Names that don't follow to_snake(), kept in line with Manic-Miner-Construction
OVERRIDES = {
    'Game_GameReset':   'game_reset',
    'GameDrawLives':    'draw_lives',
}


def to_snake(name):
    """Video_DrawRopeSeg -> video_draw_rope_seg"""
    name = name.replace('_', '')
    return re.sub(r'(?<!^)(?=[A-Z])', '_', name).lower()


RENAMES = sorted(((old, OVERRIDES.get(old, to_snake(old))) for old in _OLD_NAMES),
                 key=lambda p: -len(p[0]))


# ---------------------------------------------------------------------------
# K&R brace conversion
# ---------------------------------------------------------------------------

def _is_initializer_context(prev_stripped):
    """Return True if the standalone '{' belongs to a data initialiser."""
    return prev_stripped.endswith(('=', ',', '{', '}'))


def convert_braces(text):
    lines = text.split('\n')
    result = []

    for line in lines:
        stripped = line.strip()
        if stripped == '{' and result:
            # Find the last non-blank line we've accumulated
            prev_idx = len(result) - 1
            while prev_idx >= 0 and not result[prev_idx].strip():
                prev_idx -= 1
            if prev_idx >= 0:
                prev_stripped = result[prev_idx].rstrip().strip()
                if prev_stripped.startswith('#'):
                    pass  # never merge onto a preprocessor directive
                elif not _is_initializer_context(prev_stripped):
                    # If prev line has an inline // comment, insert '{' before it
                    prev_line = result[prev_idx].rstrip()
                    comment_pos = prev_line.find('//')
                    if comment_pos != -1:
                        result[prev_idx] = prev_line[:comment_pos].rstrip() + ' { ' + prev_line[comment_pos:]
                    else:
                        result[prev_idx] = prev_line + ' {'
                    continue   # don't append the standalone '{' line

        result.append(line)

    text = '\n'.join(result)

    # "}\n    else" -> "} else"  (handles both 'else' and 'else if')
    text = re.sub(r'\}(\n[ \t]*)else\b', '} else', text)

    # "}\nTYPENAME;" -> "} TYPENAME;"  (typedef struct/enum closing)
    text = re.sub(r'\}(\n[ \t]*)([A-Z][A-Z0-9_]+;)', r'} \2', text)

    return text


# ---------------------------------------------------------------------------
# snake_case rename
# ---------------------------------------------------------------------------

_LITERAL = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'')
_NAMES = re.compile(r'\b(' + '|'.join(re.escape(old) for old, _ in RENAMES) + r')\b')
_NEW = dict(RENAMES)


def convert_names(text):
    """Rename identifiers, leaving string and character literals untouched."""
    out, pos = [], 0
    for m in _LITERAL.finditer(text):
        out.append(_NAMES.sub(lambda n: _NEW[n.group(1)], text[pos:m.start()]))
        out.append(m.group(0))
        pos = m.end()
    out.append(_NAMES.sub(lambda n: _NEW[n.group(1)], text[pos:]))
    return ''.join(out)


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

def convert_file(path):
    with open(path, 'r', encoding='utf-8') as fh:
        text = fh.read()
    text = convert_braces(text)
    text = convert_names(text)
    with open(path, 'w', encoding='utf-8') as fh:
        fh.write(text)


if __name__ == '__main__':
    paths = sys.argv[1:]
    if not paths:
        print('usage: convert_style.py <file> [<file> ...]')
        sys.exit(1)
    for path in paths:
        convert_file(path)
        print(f'  converted {path}')
    print(f'done ({len(paths)} files)')
