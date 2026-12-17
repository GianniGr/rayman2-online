"""Tests for the native camera-axis audit, without starting either game."""
import unittest
from qa.heading_guests import read_axes, check_course


class HeadingProof(unittest.TestCase):
    def setUp(self):
        self.row = "HEADING1 70 2 3 Learn_10 1 4 543 16385 0 1"

    def test_reverse_and_blocked_motion_fail_even_with_valid_joystick(self):
        axes = {i:(1 if i<=80 else 8, 4, i, 1, 3) for i in range(1,161)}
        def travel(sign):
            return {i:(1,0,0,-min(i,80)*.1,sign*max(0,i-80)*.1,0) for i in range(161)}
        self.assertEqual(check_course(travel(1),axes)["right"]["aligned"],60)
        for sign in (-1,0):
            with self.assertRaisesRegex(RuntimeError, "reversed or stalled"):
                check_course(travel(sign),axes)

    def test_native_axes_and_repeated_reads(self):
        primary="HEADING1 72 1 1 Learn_10 4 3 552 32769 -1 0"
        result=read_axes([self.row,self.row,primary])
        self.assertEqual(result[2],{70:(1,4,543,16385,3)})
        self.assertEqual(result[1][72][3],32769)

    def test_rejects_replaced_direction_and_old_generation(self):
        for old,new in (("16385","0"),("16385","1"),(" 4 543"," 0 543"),(" 543 "," 0 "),
                        ("0 1","nan 1"),("Learn_10","Jail_20")):
            with self.subTest(old=old),self.assertRaises(RuntimeError):
                read_axes([self.row.replace(old,new)])
        with self.assertRaisesRegex(RuntimeError,"Contradictory"):
            read_axes([self.row,self.row.replace("543","544")])

