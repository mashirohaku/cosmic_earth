"""IceCube速報の変換を確認する。`python -m unittest discover -s tests` で実行。"""
import unittest

from bridge.gcn_bridge import rarity_stars, normalize


class NormalizationTest(unittest.TestCase):
    def setUp(self):
        self.notice = {"messenger": "Neutrino", "alert_tense": "current", "alert_type": "initial",
                       "event_name": ["IceCube-230416A"], "record_number": 1,
                       "ra": 345.82, "dec": 9.01, "pipeline": "Bronze Track Alert", "p_astro": 0.34064}

    def test_official_example_fields(self):
        result = normalize(self.notice)
        self.assertEqual(result["grade"], "BRONZE")
        self.assertEqual(result["id"], "IceCube-230416A")
        self.assertEqual(result["revision"], 1)
        self.assertEqual(result["ra"], 345.82)
        self.assertEqual(result["p_astro"], 0.34064)

    def test_ignore_test_and_invalid_direction(self):
        self.notice["alert_tense"] = "test"
        self.assertIsNone(normalize(self.notice))
        self.notice["alert_tense"] = "current"
        self.notice["dec"] = 91
        self.assertIsNone(normalize(self.notice))

    def test_invalid_probability_is_unknown(self):
        self.notice["p_astro"] = 5
        self.assertIsNone(normalize(self.notice)["p_astro"])

    def test_chime_and_retraction(self):
        topic = "gcn.notices.chime.frb"
        result = normalize({"id": "427325191", "alert_type": "initial", "ra": 346.77, "dec": 12.63}, topic)
        self.assertEqual(result["kind"], "CHIME RADIO BURST")
        self.assertEqual(result["id"], "427325191")
        result = normalize({"id": "427325191", "alert_type": "retraction"}, topic)
        self.assertTrue(result["retracted"])
        self.assertIsNone(result["ra"])

    def test_einstein_and_swift_without_position(self):
        ep = normalize({"id": ["01708973486"], "ra": 120, "dec": 40}, "gcn.notices.einstein_probe.wxt.alert")
        self.assertEqual(ep["kind"], "EINSTEIN X-RAY")
        swift = normalize({"id": ["694215995"], "alert_tense": "current"}, "gcn.notices.swift.bat.guano")
        self.assertEqual(swift["kind"], "SWIFT GAMMA")
        self.assertIsNone(swift["ra"])

    def test_unknown_topic_rejected(self):
        self.assertIsNone(normalize(self.notice, "unexpected"))

    def test_all_selected_sources(self):
        samples = {
            "gcn.notices.dsa110.frb": {"id": "240918aaaa", "ra": 346.77, "dec": 12.63},
            "gcn.notices.maxi.gsc.known": {"id": "0858800020", "event_name": "Swift J1858", "ra": 285.6, "dec": -9.2},
            "gcn.notices.maxi.gsc.unknown": {"id": "9995289617", "ra": 346.56, "dec": 18.61},
            "gcn.notices.superk.sn_alert": {"id": "SN.095001.000001", "alert_tense": "current", "ra": 270.82, "dec": 31.46},
            "gcn.notices.snews2.coincidence": {"id": "SNEWS_ALERT", "alert_tense": "current", "healpix_url": "https://example.com/skymap.fits"},
            "gcn.notices.icecube.lvk_nu_track_search": {"ref_ID": "S230914ak", "most_probable_direction": {"ra": 17.49, "dec": 16.18}},
            "igwn.gwalert": {"superevent_id": "S230914ak", "alert_type": "PRELIMINARY", "event": {"skymap": "..."}},
        }
        for topic, sample in samples.items():
            with self.subTest(topic=topic):
                self.assertIsNotNone(normalize(sample, topic))
        self.assertIsNone(normalize(samples["igwn.gwalert"], "igwn.gwalert")["ra"])
        self.assertEqual(normalize(samples["gcn.notices.icecube.lvk_nu_track_search"], "gcn.notices.icecube.lvk_nu_track_search")["ra"], 17.49)

    def test_retractions_and_test_events(self):
        lvk = "igwn.gwalert"
        self.assertTrue(normalize({"superevent_id": "S230914ak", "alert_type": "RETRACTION"}, lvk)["retracted"])
        self.assertIsNone(normalize({"superevent_id": "M230914ak", "alert_type": "INITIAL"}, lvk))
        self.assertIsNone(normalize({"id": "SN.TEST", "alert_tense": "test"}, "gcn.notices.superk.sn_alert"))

    def test_rarity_boundaries(self):
        settings = {"boundaries": [3, 15, 50, 150], "annual_rates": {}}
        for annual, expected in [(0, 5), (2.99, 5), (3, 4), (14, 4), (15, 3), (49, 3), (50, 2), (149, 2), (150, 1)]:
            settings["annual_rates"]["test"] = annual
            self.assertEqual(rarity_stars(settings, "test"), expected)
        for value in (None, -1, float("nan"), True):
            settings["annual_rates"]["test"] = value
            self.assertIsNone(rarity_stars(settings, "test"))
        settings["annual_rates"]["icecube_gold"] = 10
        self.notice["pipeline"] = "Gold Track Alert"
        self.assertEqual(normalize(self.notice, rarity=settings)["rarity"], 4)
        self.assertIsNone(normalize({"id": "1"}, "gcn.notices.chime.frb", settings)["rarity"])


if __name__ == "__main__":
    unittest.main()
