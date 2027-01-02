"""Fast source-contract tests for BOARDVERSE's seven game implementations.

These tests catch integration regressions in the shared Win32 source. They are
not a substitute for interactive gameplay/physics testing on Windows.
"""
from pathlib import Path
import re
import unittest

SOURCE = (Path(__file__).resolve().parents[1] / "src" / "main.cpp").read_text(encoding="utf-8")


class BoardVerseContracts(unittest.TestCase):
    def test_all_seven_games_are_registered(self):
        names = ["Ludo", "Snake & Ladder", "Pool", "Carrom", "Checkers", "Chess", "Disc Pool"]
        for name in names:
            with self.subTest(game=name):
                self.assertIn('L"' + name + '"', SOURCE)

    def test_each_game_has_a_render_branch(self):
        for game in ("LUDO", "SNAKE", "POOL", "CARROM", "CHECKERS", "CHESS", "DISCPOOL"):
            with self.subTest(game=game):
                self.assertRegex(SOURCE, r"game\s*==\s*" + game)

    def test_each_game_has_an_input_path(self):
        start = SOURCE.index("void mouseDown(")
        end = SOURCE.index("void mouseUp(", start)
        input_code = SOURCE[start:end]
        for game in ("LUDO", "SNAKE", "POOL", "CARROM", "CHECKERS", "CHESS", "DISCPOOL"):
            with self.subTest(game=game):
                self.assertIn("game==" + game, input_code)

    def test_each_game_is_resettable(self):
        start = SOURCE.index("void resetGame(")
        end = SOURCE.index("\n}", start)
        reset_code = SOURCE[start:end]
        # Ludo and Snake reset shared arrays rather than calling
        # dedicated reset functions. Verify their actual state variables.
        for marker in ("ludoProgress", "ludoHasRolled", "ludoWinner",
                       "snakePosition", "snakeWinner", "boardSize",
                       "carromReset()", "poolReset()", "discReset()"):
            with self.subTest(reset_state=marker):
                self.assertIn(marker, reset_code)
        self.assertIn("if(g==CHECKERS||g==CHESS)", reset_code)

    def test_one_player_mode_has_an_opponent_seat(self):
        for helper in ("ludoPlayerTotal", "snakePlayerTotal", "poolPlayerTotal", "discPlayerTotal"):
            with self.subTest(helper=helper):
                self.assertRegex(SOURCE, helper + r"\(\).*return playerCount==1\?2:playerCount")

    def test_ludo_ai_seat_is_rendered(self):
        self.assertIn("for(int p=0;p<ludoPlayerTotal();p++)", SOURCE)

    def test_snake_and_ladder_requires_exact_finish(self):
        self.assertIn("if(next<=1000)", SOURCE)
        self.assertIn("snakePosition[turn]==1000", SOURCE)
        self.assertIn("int x0=285,y0=210,cols=40,rows=25,sz=16", SOURCE)

    def test_pool_and_carrom_have_independent_storage(self):
        self.assertIn("static POINT carromCoins[19]", SOURCE)
        self.assertIn("static POINT poolBalls[17]", SOURCE)
        self.assertNotRegex(SOURCE, r"carromCoins\s*=\s*poolBalls")

    def test_carrom_keeps_fractional_physics_positions(self):
        self.assertIn("static double carromPX[20]", SOURCE)
        self.assertIn("carromPX[i]+=carromVX[i]", SOURCE)

    def test_pool_and_disc_pool_have_separate_motion_state(self):
        self.assertIn("static double poolVX[17]", SOURCE)
        self.assertIn("static double discVX[13]", SOURCE)
        self.assertIn("static void poolStep()", SOURCE)
        self.assertIn("static void discStep()", SOURCE)

    def test_chess_and_checkers_have_legal_move_engines(self):
        self.assertIn("legalChessMoves", SOURCE)
        self.assertIn("checkMovesFrom", SOURCE)
        self.assertIn("applyChessMove", SOURCE)
        self.assertIn("applyCheckMove", SOURCE)

    def test_disc_pool_uses_only_active_player_discs(self):
        self.assertIn("static int discObjectCount(){return discPlayerTotal()*3;}", SOURCE)
        self.assertIn("i<=discObjectCount()", SOURCE)
        self.assertIn("discPocketed[i]=(i>discObjectCount())", SOURCE)

    def test_disc_pool_player_start_positions_are_separated(self):
        self.assertIn("if(p==0)discBalls[i]", SOURCE)
        self.assertIn("else if(p==1)discBalls[i]", SOURCE)
        self.assertIn("else if(p==2)discBalls[i]", SOURCE)
        self.assertIn("else discBalls[i]", SOURCE)

    def test_carrom_requires_queen_cover_to_win(self):
        self.assertIn("carromQueenState==2&&carromLastTeam==winningTeam", SOURCE)
        self.assertIn("static int carromCoinTeam(int i)", SOURCE)

    def test_large_board_moves_use_rule_validation(self):
        self.assertIn("static bool largeMoveLegal(", SOURCE)
        self.assertIn("if(largeMoveLegal(sr,sc,r,c))", SOURCE)
        self.assertIn("if(type==3)return (ar==2&&ac==1)||(ar==1&&ac==2)", SOURCE)


    def test_picture_recognizer_checks_real_file_signatures(self):
        for marker in ('recognizePictureFormat', 'return L"PNG"', 'return L"JPEG"', 'return L"BMP"', 'return L"GIF"'):
            with self.subTest(marker=marker):
                self.assertIn(marker, SOURCE)

    def test_picture_decoder_uses_windows_wic_and_gdi_alpha_blending(self):
        for marker in ('IWICImagingFactory', 'CreateDecoderFromFilename',
                       'GUID_WICPixelFormat32bppPBGRA', 'CreateDIBSection',
                       'AlphaBlend', 'MAX_PICTURE_LIBRARY=96'):
            with self.subTest(marker=marker):
                self.assertIn(marker, SOURCE)

    def test_selected_board_piece_can_import_and_remove_a_picture(self):
        for marker in ('importPictureForSelectedPiece', 'removePictureFromSelectedPiece',
                       'GetOpenFileNameW', 'IMPORT PICTURE', 'REMOVE PICTURE'):
            with self.subTest(marker=marker):
                self.assertIn(marker, SOURCE)

    def test_custom_piece_picture_moves_with_chess_and_checkers_pieces(self):
        for marker in ('static int piecePicture[24][24]', 'movePiecePicture(fr,fc,tr,tc)',
                       'movePiecePicture(sr,sc,dr,dc)',
                       'drawPiecePicture(h,piecePicture[r][c]'):
            with self.subTest(marker=marker):
                self.assertIn(marker, SOURCE)

    def test_picture_library_is_released_on_exit_and_build_links_native_apis(self):
        self.assertIn('shutdownPictureSystem();', SOURCE)
        build = (Path(__file__).resolve().parents[1] / ".github" / "workflows" / "build.yml").read_text(encoding="utf-8")
        for lib in ('-lcomdlg32', '-lwindowscodecs', '-lole32', '-luuid', '-lmsimg32'):
            with self.subTest(library=lib):
                self.assertIn(lib, build)

    def test_picture_customization_can_select_any_own_piece(self):
        self.assertIn("if(board[r][c]&&chessOwner(board[r][c])==turn)selected=r*8+c;", SOURCE)
        self.assertIn("if(board[r][c]&&((board[r][c]-1)/2)==turn)selected=r*8+c;", SOURCE)

    def test_window_uses_a_persistent_double_buffer_for_painting(self):
        for marker in ("static HDC backBufferDC", "CreateCompatibleBitmap",
                       "ensureBackBuffer(target,width,height)",
                       "BitBlt(target,0,0,width,height,backBufferDC,0,0,SRCCOPY)",
                       "releaseBackBuffer();"):
            with self.subTest(marker=marker):
                self.assertIn(marker, SOURCE)

    def test_paint_composes_scene_offscreen_before_presenting(self):
        start = SOURCE.index("void paint(){")
        end = SOURCE.index("static bool largeMoveLegal", start)
        paint_code = SOURCE[start:end]
        self.assertLess(paint_code.index("pixelBackdrop(backBufferDC"), paint_code.index("BitBlt("))
        self.assertIn("pixelBackdrop(target", paint_code)

    def test_classic_pixel_art_and_material_rendering_are_registered(self):
        for marker in ("drawPixelSprite12", "static const char* pawn[12]",
                       "THE CLASSIC GAME ROOM", "RGB(37,104,61)",
                       "RGB(43,116,92)", "woodTexture(h,x-8,y-8,n*cs+16"):
            with self.subTest(marker=marker):
                self.assertIn(marker, SOURCE)

    def test_chess_checkers_and_ludo_use_custom_pixel_sprites(self):
        self.assertIn("drawPixelSprite12(h,cx,cy,cell,sprite", SOURCE)
        self.assertIn("drawPixelPawn(HDC", SOURCE)
        self.assertIn("drawCheckSprite(HDC", SOURCE)
        self.assertIn("drawPixelPawn(h,px,py,cs-2,ludoColors[p]);", SOURCE)

if __name__ == "__main__":
    unittest.main(verbosity=2)
