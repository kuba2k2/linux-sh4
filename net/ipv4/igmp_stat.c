/*
 *---------------------------------------------------------------------------
 *
 * igmp_stat.c
 *
 * Copyright (c) 2013-2014 ARRIS Enterprises, Inc.
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. The name of the author may not be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 *
 * Alternatively, this software may be distributed under the terms of the
 * GNU General Public License ("GPL") version 2 as published by the Free
 * Software Foundation.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * GPLv2 license:
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program; if not, write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 *
 *---------------------------------------------------------------------------
 */

#include <linux/version.h>
#include "linux/igmp.h"
#include "linux/igmp_stat.h"

#define IGMP_STAT_MAX_SIZE (PAGE_SIZE / sizeof(struct ip_igmp_statistics))

struct ip_igmp_statistics {
	struct ip_igmp_statistics	*next;
	u32				multiaddr;
	u16				joins;
	u16				leaves;
	s32				join_delay;
};

struct igmp_stat_context {
	struct ip_igmp_statistics	*igmp_statistics;
	struct ip_igmp_statistics	*igmp_stat_first;
	struct ip_igmp_statistics	*igmp_stat_last;
	u16				igmp_stat_size;
	bool				enable_igmp_stat;
};

void igmp_destroy_statistic(void **v)
{
	struct igmp_stat_context *c;

	if (v == NULL) return;
	c = (struct igmp_stat_context *)*v;
	if (c == NULL) return;
	if (c->igmp_statistics != NULL) {
		kfree(c->igmp_statistics);
	}
	c->igmp_statistics = NULL;
	c->igmp_stat_first = NULL;
	c->igmp_stat_last = NULL;
	c->igmp_stat_size = 0;
	kfree(c);
	*v = NULL;
}

void igmp_init_statistic(void **igmp_stat)
{
	unsigned int mem_size = IGMP_STAT_MAX_SIZE * sizeof(struct ip_igmp_statistics);
	struct igmp_stat_context *c;

	if (igmp_stat == NULL) return;
	*igmp_stat = NULL;
	c = kmalloc(sizeof(struct igmp_stat_context), GFP_KERNEL);
	if (c == NULL) {
		printk(KERN_ERR "Can't allocate memory for igmp_stat_context\n");
		return;
	}

	c->igmp_stat_first = NULL;
	c->igmp_stat_last = NULL;
	c->igmp_stat_size = 0;
	c->igmp_statistics = kmalloc(mem_size, GFP_KERNEL);
	if (c->igmp_statistics == NULL) {
		kfree(c);
		printk(KERN_ERR "Can't allocate %u bytes for IGMP statistics\n", mem_size);
		return;
	}
	memset(c->igmp_statistics, 0, mem_size);
	*igmp_stat = c;
};

void igmp_enable_statistic(void *v, bool enable)
{
	struct igmp_stat_context *c = (struct igmp_stat_context *)v;
	if (c == NULL) return;
	c->enable_igmp_stat = enable;
}

bool igmp_stat_is_enabled(void *v)
{
	struct igmp_stat_context *c = (struct igmp_stat_context *)v;
	if (c == NULL) return false;
	return c->enable_igmp_stat;
}

void igmp_clear_statistic(void *v)
{
	struct igmp_stat_context *c = (struct igmp_stat_context *)v;
	if (c == NULL) return;
	if (c->igmp_stat_size > 0)
		memset(c->igmp_statistics, 0, IGMP_STAT_MAX_SIZE * sizeof(struct ip_igmp_statistics));

	c->igmp_stat_first = NULL;
	c->igmp_stat_last = NULL;
	c->igmp_stat_size = 0;
}

void igmp_update_statistic(void *v, __be32 addr, enum igmp_statistic_state state, __be32 delay)
{
	struct ip_igmp_statistics *st = NULL, *st_prev = NULL;
	struct igmp_stat_context *c = (struct igmp_stat_context *)v;

	if (c == NULL) return;

	if (!c->enable_igmp_stat || (c->igmp_statistics == NULL))
		return;

	if (addr == IGMP_ALL_HOSTS)
		return;

	for (st=c->igmp_stat_first; st; st=st->next) {
		if (st->multiaddr == addr)
			break;
		if (st != c->igmp_stat_last || c->igmp_stat_size < IGMP_STAT_MAX_SIZE)
			st_prev = st;
	}
	if (st == NULL) {
		if (c->igmp_stat_size < IGMP_STAT_MAX_SIZE) {
			c->igmp_stat_last = &c->igmp_statistics[c->igmp_stat_size];
			++c->igmp_stat_size;
		}
		st = c->igmp_stat_last;
		st->joins = 0;
		st->leaves = 0;
		st->join_delay = 0;
		st->multiaddr = addr;
	}

	/* Least Recently Used algorithm:
	 put this multicast address at the head.*/
	if (c->igmp_stat_first != st) {
		if (st_prev != NULL) {
			st_prev->next = st->next;
			if (st_prev->next == NULL) {
				c->igmp_stat_last = st_prev;
			}
		}
		st->next = c->igmp_stat_first;
		c->igmp_stat_first = st;
	}

	switch (state) {
	case IGMP_SET_JOIN_DELAY:
		st->join_delay = st->join_delay < delay ? delay : st->join_delay;
		break;
	case IGMP_JOIN_GROUP:
		st->joins++;
		break;
	case IGMP_LEAVE_GROUP:
		st->leaves++;
		break;
	default:
		break;
	}
}

void igmp_stat_check_join_delay(struct in_device *in_dev, u32 group)
{
	struct ip_mc_list *mc_list;

	if (in_dev == NULL) return;

	for (mc_list = in_dev->mc_list; mc_list!= NULL; mc_list = mc_list->next) {
		if (group == mc_list->multiaddr
		    && !ktime_equal(mc_list->join_time, net_invalid_timestamp())) {
			s32 join_delay = ktime_us_delta(ktime_get_real(), mc_list->join_time);
			mc_list->join_time = net_invalid_timestamp();
			if (join_delay > 0) {
#if LINUX_VERSION_CODE <= KERNEL_VERSION(2,6,32)
				write_lock_bh(&in_dev->mc_list_lock);
#endif
				igmp_update_statistic(in_dev->igmp_stat, mc_list->multiaddr, IGMP_SET_JOIN_DELAY, join_delay);
#if LINUX_VERSION_CODE <= KERNEL_VERSION(2,6,32)
				write_unlock_bh(&in_dev->mc_list_lock);
#endif
			}
		}
	}
}

struct igmp_stat_iter_state {
	struct seq_net_private p;
	struct net_device *dev;
	struct in_device *in_dev;
};

#define igmp_stat_seq_private(seq)	((struct igmp_stat_iter_state *)(seq)->private)

static struct ip_igmp_statistics *igmp_stat_get_first(struct seq_file *seq)
{
	struct net *net = seq_file_net(seq);
	struct ip_igmp_statistics *im = NULL;
	struct igmp_stat_iter_state *state = igmp_stat_seq_private(seq);
	struct igmp_stat_context *c;

	state->in_dev = NULL;
	for_each_netdev(net, state->dev) {
		struct in_device *in_dev;
		in_dev = in_dev_get(state->dev);
		if (!in_dev)
			continue;
#if LINUX_VERSION_CODE <= KERNEL_VERSION(2,6,32)
		read_lock(&in_dev->mc_list_lock);
#endif
		c = (struct igmp_stat_context *)in_dev->igmp_stat;
		im = c != NULL ? c->igmp_stat_first : NULL;
		if (im) {
			state->in_dev = in_dev;
			break;
		}
#if LINUX_VERSION_CODE <= KERNEL_VERSION(2,6,32)
		read_unlock(&in_dev->mc_list_lock);
#endif
		in_dev_put(in_dev);
	}
	return im;
}

static struct ip_igmp_statistics *igmp_stat_get_next(struct seq_file *seq, struct ip_igmp_statistics *im)
{
	struct igmp_stat_iter_state *state = igmp_stat_seq_private(seq);
	struct igmp_stat_context *c;
	im = im->next;
	while (!im) {
		if (likely(state->in_dev != NULL)) {
			igmp_clear_statistic(state->in_dev->igmp_stat);
#if LINUX_VERSION_CODE <= KERNEL_VERSION(2,6,32)
			read_unlock(&state->in_dev->mc_list_lock);
#endif
			in_dev_put(state->in_dev);
		}
		state->dev = next_net_device(state->dev);
		if (!state->dev) {
			state->in_dev = NULL;
			break;
		}
		state->in_dev = in_dev_get(state->dev);
		if (!state->in_dev)
			continue;
#if LINUX_VERSION_CODE <= KERNEL_VERSION(2,6,32)
		read_lock(&state->in_dev->mc_list_lock);
#endif
		c = (struct igmp_stat_context *)state->in_dev->igmp_stat;
		im = c != NULL ? c->igmp_stat_first : NULL;
	}
	return im;
}

static struct ip_igmp_statistics *igmp_stat_get_idx(struct seq_file *seq, loff_t pos)
{
	struct ip_igmp_statistics *im = igmp_stat_get_first(seq);
	if (im)
		while (pos && (im = igmp_stat_get_next(seq, im)) != NULL)
			--pos;
	return pos ? NULL : im;
}

static void *igmp_stat_seq_start(struct seq_file *seq, loff_t *pos)
	__acquires(dev_base_lock)
{
	read_lock(&dev_base_lock);
	return *pos ? igmp_stat_get_idx(seq, *pos - 1) : SEQ_START_TOKEN;
}

static void *igmp_stat_seq_next(struct seq_file *seq, void *v, loff_t *pos)
{
	struct ip_igmp_statistics *im;
	if (v == SEQ_START_TOKEN)
		im = igmp_stat_get_first(seq);
	else
		im = igmp_stat_get_next(seq, v);
	++*pos;
	return im;
}

static void igmp_stat_seq_stop(struct seq_file *seq, void *v)
	__releases(dev_base_lock)
{
	struct igmp_stat_iter_state *state = igmp_stat_seq_private(seq);
	if (likely(state->in_dev != NULL)) {
#if LINUX_VERSION_CODE <= KERNEL_VERSION(2,6,32)
		read_unlock(&state->in_dev->mc_list_lock);
#endif
		in_dev_put(state->in_dev);
		state->in_dev = NULL;
	}
	state->dev = NULL;
	read_unlock(&dev_base_lock);
}

static int igmp_stat_seq_show(struct seq_file *seq, void *v)
{
	if (v != SEQ_START_TOKEN) {
		struct ip_igmp_statistics *im = (struct ip_igmp_statistics *)v;
		if (im->multiaddr != 0) {
			seq_printf(seq,
				   "0x%x %u %u %d\n",
				   im->multiaddr, im->joins,
				   im->leaves, im->join_delay);
		}
	}
	return 0;
}

static ssize_t igmp_stat_write(struct file *file,
			const char __user *input,
			size_t size, loff_t *loff)
{
	/* 1 - enable igmp statistics, anything else - disable */
	char buf[1];
	struct proc_dir_entry *pde = PDE(file->f_path.dentry->d_inode);
	struct net *net = PDE_NET(pde);
	struct net_device *dev;

	if (size > sizeof(buf))
		size = sizeof(buf);
	if (copy_from_user(buf, input, size))
		return -EFAULT;

	for_each_netdev(net, dev) {
		struct in_device *in_dev = in_dev_get(dev);

		if (in_dev != NULL) {
			igmp_enable_statistic(in_dev->igmp_stat, buf[0] == '1');
			if (!igmp_stat_is_enabled(in_dev->igmp_stat)) {
				igmp_clear_statistic(in_dev->igmp_stat);
			}
 			in_dev_put(in_dev);
		}
	}
	return size + 1;
};

const struct seq_operations igmp_stat_seq_ops = {
	.start	= igmp_stat_seq_start,
	.next	= igmp_stat_seq_next,
	.stop	= igmp_stat_seq_stop,
	.show	= igmp_stat_seq_show,
};

static int igmp_stat_seq_open(struct inode *inode, struct file *file)
{
	return seq_open_net(inode, file, &igmp_stat_seq_ops,
			    sizeof(struct igmp_stat_iter_state));
};

static struct file_operations igmp_stat_seq_fops = {
	.open	=	igmp_stat_seq_open,
	.read	=	seq_read,
	.write	=	igmp_stat_write,
	.llseek =	seq_lseek,
	.release=	seq_release_net,
};

struct proc_dir_entry* create_igmp_stat_proc(struct net *net, struct module *owner)
{
	igmp_stat_seq_fops.owner = owner;
	return proc_net_fops_create(net, "igmp_stat", S_IALLUGO, &igmp_stat_seq_fops);
}

void remove_igmp_stat_proc(struct net *net)
{
	proc_net_remove(net, "igmp_stat");
}
