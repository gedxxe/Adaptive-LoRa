"""Arms of the ladder: the design and the switches of engine.patch. stock0 and cal0 are stock and cal, for the engine without the patch."""
S = 'v11'; D = 'dense'
ARMS = {
 'stock0': (S, {}), 'stock': (S, {}), 'cal': (D, {}), 'cal0': (D, {}),
 'hear': (S, {'x_hear': 1}), 'nocoll': (S, {'open_share': 1}), 'nocoll2': (S, {'open_share': 2}),
 'keep': (S, {'x_keep': 7200}), 'link_now': (S, {'x_link': 1}), 'link_cal': (S, {'x_link': 2, 'STEP': 1}),
 'rate': (S, {'x_demand': 1}), 'times': (S, {'x_demand': 2}), 'free': (S, {'x_free': 1}),
 'queue9': (S, {'x_queue': 9}), 'queue9na': (S, {'x_queue': 9, 'x_no_ack': 1}), 'held1': (S, {'held_turns': 1}),
 'sf10': (S, {'beacon_sf': 10}),
 'cal_ack': (D, {'x_cal_ack': 1}), 'cal_lose': (D, {'x_cal_lose': 1}), 'cal_sf10': (D, {'fixed_link_step': 3}),
 'cal_equal': (D, {'fixed_weight': 0}), 'cal_all': (D, {'x_cal_ack': 1, 'x_cal_lose': 1, 'fixed_link_step': 3, 'fixed_weight': 0}),
 'keep_c': (S, {'x_keep': 7200, 'x_confirm': 1}), 'keep960': (S, {'x_keep': 960}), 'keep2400': (S, {'x_keep': 2400}),
 'confirm': (S, {'x_confirm': 1}), 'keep_c_held1': (S, {'x_keep': 7200, 'x_confirm': 1, 'held_turns': 1}),
 'keep_c_q9': (S, {'x_keep': 7200, 'x_confirm': 1, 'x_queue': 9}),
 'hear_q9': (S, {'x_hear': 1, 'x_queue': 9}), 'hear_q9_free': (S, {'x_hear': 1, 'x_queue': 9, 'x_free': 1}),
 'all': (S, {'x_hear': 1, 'x_confirm': 1, 'x_queue': 9, 'x_free': 1, 'x_link': 2, 'STEP': 1, 'x_demand': 2}),
 'all_now': (S, {'x_hear': 1, 'x_confirm': 1, 'x_queue': 9, 'x_free': 1, 'x_link': 1, 'x_demand': 2}),
 'keep_c_q9_link': (S, {'x_keep': 7200, 'x_confirm': 1, 'x_queue': 9, 'x_link': 2, 'STEP': 1}),
 'keep_c_q9_link_rate': (S, {'x_keep': 7200, 'x_confirm': 1, 'x_queue': 9, 'x_link': 2, 'STEP': 1, 'x_demand': 1}),
 'keep_c_q9_link_rate_free': (S, {'x_keep': 7200, 'x_confirm': 1, 'x_queue': 9, 'x_link': 2, 'STEP': 1, 'x_demand': 1, 'x_free': 1}),
}
for name in ('stock', 'cal', 'keep', 'keep_c', 'confirm', 'hear', 'nocoll2', 'sf10', 'free', 'link_cal'):
    kind, extra = ARMS[name]
    ARMS['n_' + name] = (kind, extra | {'NEWEST': 1})
